// Host-free checks for Zero Chorus's render quanta, reset, and preset state.
//
// The chorus DSP runs one sample at a time. A 64-sample counter only refreshes
// the smoothed coefficients; it is not a render size. Hosts still pass odd
// block sizes and split a block on parameter events. These tests lock:
//   * odd and non-multiple-of-64 blocks match a 1-sample render
//   * a parameter event that splits a block matches applying that event by hand
//   * a render larger than maximumFramesToRender is rejected
//   * reset() clears delay and LFO state and keeps the host sample rate and parameters
//   * parameter snapshots round-trip, including across a sample-rate change
//   * factory presets are a stable cached table
//   * 44.1 / 48 / 88.2 / 96 kHz and the parameter extremes stay finite

#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <limits>
#include <string>
#include <vector>

#include "ChorusDSPKernel.hpp"

static int g_fails = 0;

static void expect(bool ok, const char* msg) {
    if (!ok) {
        std::fprintf(stderr, "FAIL: %s\n", msg);
        g_fails++;
    }
}

static void setup(ChorusDSPKernel& k) {
    k.init(2, 44100.0);
    k.maximumFramesToRender = 512;
    k.setParameter(ChorusParamDelay, 10.0f);
    k.setParameter(ChorusParamRate, 2.0f);
    k.setParameter(ChorusParamDepth, 10.0f);
    k.setParameter(ChorusParamFeedback, 0.0f);
    k.setParameter(ChorusParamMix, 25.0f);
}

static void makeInput(std::vector<float>& L, std::vector<float>& R, int n, double rate) {
    L.resize(n);
    R.resize(n);
    for (int i = 0; i < n; i++) {
        L[i] = 0.45f * std::sin(2.0 * 3.141592653589793 * 220.0 * i / rate);
        R[i] = 0.30f * std::sin(2.0 * 3.141592653589793 * 330.0 * i / rate);
        if (i % 64 == 0) {
            L[i] = 0.8f;
        }
    }
}

struct Stereo {
    std::vector<float> L, R;
};

static bool finiteStereo(const Stereo& s) {
    for (size_t i = 0; i < s.L.size(); i++) {
        if (!std::isfinite(s.L[i]) || !std::isfinite(s.R[i])) {
            return false;
        }
    }
    return true;
}

static Stereo renderBlocks(const std::vector<float>& inL, const std::vector<float>& inR,
                           const std::vector<int>& blocks, ChorusDSPKernel& k) {
    Stereo out;
    out.L.assign(inL.size(), -999.f);
    out.R.assign(inR.size(), -999.f);
    int pos = 0;
    for (int n : blocks) {
        AudioBufferList inSlice, outSlice;
        std::memset(&inSlice, 0, sizeof(inSlice));
        std::memset(&outSlice, 0, sizeof(outSlice));
        inSlice.mNumberBuffers = 2;
        inSlice.mBuffers[0].mNumberChannels = 1;
        inSlice.mBuffers[0].mData = const_cast<float*>(inL.data() + pos);
        inSlice.mBuffers[0].mDataByteSize = (UInt32)(n * sizeof(float));
        inSlice.mBuffers[1] = inSlice.mBuffers[0];
        inSlice.mBuffers[1].mData = const_cast<float*>(inR.data() + pos);
        outSlice.mNumberBuffers = 2;
        outSlice.mBuffers[0].mNumberChannels = 1;
        outSlice.mBuffers[0].mData = out.L.data() + pos;
        outSlice.mBuffers[0].mDataByteSize = (UInt32)(n * sizeof(float));
        outSlice.mBuffers[1] = outSlice.mBuffers[0];
        outSlice.mBuffers[1].mData = out.R.data() + pos;
        k.setBuffers(&inSlice, &outSlice);
        k.process((AUAudioFrameCount)n, 0);
        pos += n;
    }
    return out;
}

static std::vector<int> patternBlocks(int n, const int* pattern, int npat) {
    std::vector<int> blocks;
    int left = n;
    int i = 0;
    while (left > 0) {
        int take = pattern[i % npat];
        if (take > left) {
            take = left;
        }
        blocks.push_back(take);
        left -= take;
        i++;
    }
    return blocks;
}

static void checkIdentical(const Stereo& a, const Stereo& b, const char* name) {
    expect(a.L.size() == b.L.size(), name);
    bool ok = a.L.size() == b.L.size();
    for (size_t i = 0; ok && i < a.L.size(); i++) {
        if (a.L[i] != b.L[i] || a.R[i] != b.R[i]) {
            ok = false;
            std::fprintf(stderr, "  first mismatch at %zu (%g vs %g)\n", i, a.L[i], b.L[i]);
        }
    }
    expect(ok, name);
}

static void testOddBlocks() {
    const int N = 512;
    std::vector<float> inL, inR;
    makeInput(inL, inR, N, 44100.0);
    ChorusDSPKernel reference;
    setup(reference);
    Stereo one = renderBlocks(inL, inR, std::vector<int>(N, 1), reference);

    const int ones[1] = {1};
    const int sizes[8] = {1, 7, 13, 63, 64, 65, 137, 511};
    const int mix[8] = {7, 1, 13, 63, 64, 65, 137, 9};
    const int tail[2] = {137, 1};
    const int sixtyfive[1] = {65};
    const int* patterns[] = {ones, sizes, mix, tail, sixtyfive};
    const int counts[] = {1, 8, 8, 2, 1};
    const char* names[] = {
        "1-sample blocks match 1-sample reference",
        "1, 7, 13, 63, 64, 65, 137, 511 match 1-sample reference",
        "mixed odd blocks match 1-sample reference",
        "137 then 1 matches 1-sample reference",
        "65-sample blocks match 1-sample reference",
    };
    for (int p = 0; p < 5; p++) {
        ChorusDSPKernel k;
        setup(k);
        Stereo host = renderBlocks(inL, inR, patternBlocks(N, patterns[p], counts[p]), k);
        expect(finiteStereo(host), names[p]);
        checkIdentical(one, host, names[p]);
    }

    ChorusDSPKernel aligned;
    setup(aligned);
    Stereo blocks64 = renderBlocks(inL, inR, std::vector<int>(N / 64, 64), aligned);
    checkIdentical(one, blocks64, "64-sample blocks match 1-sample reference");
}

struct Ev {
    int sample;
    AUParameterAddress address;
    float value;
    AUAudioFrameCount ramp;
};

static Stereo renderEvents(const std::vector<float>& inL, const std::vector<float>& inR,
                           const std::vector<int>& blocks, const std::vector<Ev>& events,
                           ChorusDSPKernel& k) {
    Stereo out;
    out.L.assign(inL.size(), -999.f);
    out.R.assign(inR.size(), -999.f);
    int pos = 0;
    for (int n : blocks) {
        AURenderEvent storage[8];
        std::memset(storage, 0, sizeof(storage));
        int ne = 0;
        for (const Ev& e : events) {
            // A stamp before this block is included on the first block so a
            // host event from the previous render is still applied, not read as
            // a huge unsigned frame count.
            bool inBlock = e.sample >= pos && e.sample < pos + n;
            bool beforeFirst = pos == 0 && e.sample < 0;
            if ((inBlock || beforeFirst) && ne < 8) {
                storage[ne].parameter.head.eventType = AURenderEventParameterRamp;
                storage[ne].parameter.head.eventSampleTime = e.sample;
                storage[ne].parameter.parameterAddress = e.address;
                storage[ne].parameter.value = e.value;
                storage[ne].parameter.rampDurationSampleFrames = e.ramp;
                ne++;
            }
        }
        for (int i = 0; i < ne; i++) {
            storage[i].parameter.head.next = (i + 1 < ne) ? &storage[i + 1] : nullptr;
        }
        AudioBufferList inSlice, outSlice;
        std::memset(&inSlice, 0, sizeof(inSlice));
        std::memset(&outSlice, 0, sizeof(outSlice));
        inSlice.mNumberBuffers = 2;
        inSlice.mBuffers[0].mNumberChannels = 1;
        inSlice.mBuffers[0].mData = const_cast<float*>(inL.data() + pos);
        inSlice.mBuffers[0].mDataByteSize = (UInt32)(n * sizeof(float));
        inSlice.mBuffers[1] = inSlice.mBuffers[0];
        inSlice.mBuffers[1].mData = const_cast<float*>(inR.data() + pos);
        outSlice.mNumberBuffers = 2;
        outSlice.mBuffers[0].mNumberChannels = 1;
        outSlice.mBuffers[0].mData = out.L.data() + pos;
        outSlice.mBuffers[0].mDataByteSize = (UInt32)(n * sizeof(float));
        outSlice.mBuffers[1] = outSlice.mBuffers[0];
        outSlice.mBuffers[1].mData = out.R.data() + pos;
        k.setBuffers(&inSlice, &outSlice);
        AudioTimeStamp ts;
        std::memset(&ts, 0, sizeof(ts));
        ts.mSampleTime = pos;
        k.processWithEvents(&ts, (AUAudioFrameCount)n, ne ? &storage[0] : nullptr);
        pos += n;
    }
    return out;
}

static void testEvents() {
    const int N = 512;
    std::vector<float> inL, inR;
    makeInput(inL, inR, N, 44100.0);
    std::vector<Ev> events = {
        {10, ChorusParamMix, 0.f, 0},
        {13, ChorusParamDelay, 0.f, 0},
        {65, ChorusParamRate, 8.f, 64},
        {137, ChorusParamDepth, 80.f, 32},
        {511, ChorusParamMix, 90.f, 0},
    };
    ChorusDSPKernel whole;
    setup(whole);
    Stereo one = renderEvents(inL, inR, {N}, events, whole);

    const int mixPat[8] = {1, 7, 13, 63, 64, 65, 137, 9};
    ChorusDSPKernel split;
    setup(split);
    Stereo host = renderEvents(inL, inR, patternBlocks(N, mixPat, 8), events, split);
    expect(finiteStereo(host), "automation splits stay finite");
    checkIdentical(one, host, "odd blocks with sample-accurate events match one render");

    ChorusDSPKernel untouched;
    setup(untouched);
    Stereo dryish = renderBlocks(inL, inR, {N}, untouched);
    bool differed = false;
    for (int i = 0; i < N; i++) {
        if (one.L[i] != dryish.L[i] || one.R[i] != dryish.R[i]) {
            differed = true;
            break;
        }
    }
    expect(differed, "parameter automation changes the render");
    expect(whole.getParameter(ChorusParamMix) == 90.f, "last automation value is the parameter goal");
}

static void testPastEventDoesNotReadPastBlock() {
    const int N = 37;
    std::vector<float> inL, inR;
    makeInput(inL, inR, N, 44100.0);
    ChorusDSPKernel k;
    setup(k);
    std::vector<Ev> events = {
        {-5, ChorusParamMix, 100.f, 0},
    };
    Stereo host = renderEvents(inL, inR, {N}, events, k);
    expect(finiteStereo(host), "event stamped before the buffer stays inside the block");
    expect(k.getParameter(ChorusParamMix) == 100.f, "past event is still applied");
}

static void testRejectsTooManyFrames() {
    ChorusDSPKernel k;
    setup(k);
    k.maximumFramesToRender = 512;
    std::vector<float> inL(513), inR(513), outL(513, 42.f), outR(513, 42.f);
    for (int i = 0; i < 513; i++) {
        inL[i] = 0.2f;
        inR[i] = -0.2f;
    }
    AudioBufferList inBl, outBl;
    std::memset(&inBl, 0, sizeof(inBl));
    std::memset(&outBl, 0, sizeof(outBl));
    inBl.mNumberBuffers = 2;
    inBl.mBuffers[0].mNumberChannels = 1;
    inBl.mBuffers[0].mData = inL.data();
    inBl.mBuffers[0].mDataByteSize = 512 * sizeof(float);
    inBl.mBuffers[1] = inBl.mBuffers[0];
    inBl.mBuffers[1].mData = inR.data();
    outBl.mNumberBuffers = 2;
    outBl.mBuffers[0].mNumberChannels = 1;
    outBl.mBuffers[0].mData = outL.data();
    outBl.mBuffers[0].mDataByteSize = 512 * sizeof(float);
    outBl.mBuffers[1] = outBl.mBuffers[0];
    outBl.mBuffers[1].mData = outR.data();
    k.setBuffers(&inBl, &outBl);
    k.process(513, 0);
    expect(k.testExceeded(), "frameCount above maximumFramesToRender is rejected");
    expect(outL[0] == 42.f && outR[0] == 42.f, "rejected render does not write output");
}

static void testMonoBuffer() {
    ChorusDSPKernel k;
    setup(k);
    const int N = 32;
    std::vector<float> inL(N), outL(N, -1.f);
    for (int i = 0; i < N; i++) {
        inL[i] = 0.25f;
    }
    AudioBufferList inBl, outBl;
    std::memset(&inBl, 0, sizeof(inBl));
    std::memset(&outBl, 0, sizeof(outBl));
    inBl.mNumberBuffers = 1;
    inBl.mBuffers[0].mNumberChannels = 1;
    inBl.mBuffers[0].mData = inL.data();
    inBl.mBuffers[0].mDataByteSize = (UInt32)(N * sizeof(float));
    inBl.mBuffers[1].mData = nullptr;
    outBl.mNumberBuffers = 1;
    outBl.mBuffers[0].mNumberChannels = 1;
    outBl.mBuffers[0].mData = outL.data();
    outBl.mBuffers[0].mDataByteSize = (UInt32)(N * sizeof(float));
    outBl.mBuffers[1].mData = nullptr;
    k.setBuffers(&inBl, &outBl);
    k.process(N, 0);
    bool finite = true;
    for (int i = 0; i < N; i++) {
        if (!std::isfinite(outL[i])) {
            finite = false;
        }
    }
    expect(finite, "a single buffer does not read a missing right channel");
}

static bool sameState(const ChorusDSPKernel::ParameterState& a, const ChorusDSPKernel::ParameterState& b) {
    return a.delay == b.delay && a.rate == b.rate && a.depth == b.depth
        && a.feedback == b.feedback && a.mix == b.mix
        && a.presetNumber == b.presetNumber;
}

static void testStateRoundTrip() {
    ChorusDSPKernel k;
    setup(k);
    expect(k.applyFactoryPreset(2), "Lush preset applies");
    ChorusDSPKernel::ParameterState saved = k.captureParameterState();
    expect(saved.presetNumber == 2, "preset number is stored in the snapshot");
    expect(saved.delay == 16.f && saved.mix == 48.f, "Lush preset values are the snapshot");
    k.setParameter(ChorusParamMix, 5.f);
    k.setParameter(ChorusParamDelay, 4.f);
    k.restoreParameterState(saved);
    expect(sameState(saved, k.captureParameterState()), "state save/restore round-trips parameters");

    k.init(2, 96000.0);
    k.reset();
    expect(k.getParameter(ChorusParamDelay) == 16.f, "sample-rate change does not reset delay");
    expect(k.getParameter(ChorusParamMix) == 48.f, "sample-rate change does not reset mix");
    expect(k.getParameter(ChorusParamRate) == 0.7f, "sample-rate change does not reset rate");
    expect(k.testSampleRate() == 96000.f, "kernel keeps the host sample rate");
    expect(k.testSamplingFrequency() == 96000, "reset keeps the host sample rate");
}

static void testResetClearsState() {
    ChorusDSPKernel fresh;
    setup(fresh);
    expect(fresh.testCoefficientsFinite(), "a new chorus has finite coefficients");
    expect(fresh.testSmootherCoeff() == 0.01f, "smoother coefficient is initialized");
    expect(fresh.testSilenceCounter() == 44100, "a new chorus starts idle");
    expect(fresh.testLfoPhase() == 0.f, "a new chorus LFO starts at zero");

    ChorusDSPKernel a, b;
    setup(a);
    setup(b);
    const int N = 128;
    std::vector<float> inL, inR;
    makeInput(inL, inR, N, 44100.0);
    Stereo ha = renderBlocks(inL, inR, {N}, a);
    Stereo hb = renderBlocks(inL, inR, {N}, b);
    checkIdentical(ha, hb, "two fresh kernels match on the first block");
    expect(finiteStereo(ha), "first block is finite");
    expect(a.testDelayEnergy() > 0.f, "rendering fills the delay lines");
    expect(a.testSilenceCounter() < 44100, "audio leaves the idle bypass");
    expect(a.testLfoPhase() != 0.f, "the LFO advances while rendering");

    float delay = a.getParameter(ChorusParamDelay);
    float mix = a.getParameter(ChorusParamMix);
    a.init(2, 48000.0);
    Stereo afterRate = renderBlocks(inL, inR, {N}, a);
    expect(finiteStereo(afterRate), "48 kHz render is finite");
    expect(a.testSamplingFrequency() == 48000, "render follows the host sample rate");
    a.reset();
    expect(a.testSamplingFrequency() == 48000, "reset does not retune the smoother back to 44100");
    expect(a.testSampleRate() == 48000.f, "reset keeps the kernel sample rate");
    expect(a.testDelayEnergy() == 0.f, "reset clears both delay lines");
    expect(a.testFilterEnergy() == 0.f, "reset clears the low-pass memory");
    expect(a.testLfoPhase() == 0.f, "reset clears the LFO phase");
    expect(a.testSilenceCounter() == 44100, "reset returns the silence bypass to idle");
    expect(a.testUpdateCounter() == 0, "reset clears the coefficient update counter");
    expect(a.getParameter(ChorusParamDelay) == delay, "reset keeps the delay parameter");
    expect(a.getParameter(ChorusParamMix) == mix, "reset keeps the mix parameter");
    float expected = 0.01f * 48000.0f / 44100.0f;
    expect(a.testSmootherCoeff() == expected, "reset retunes the smoother to the host rate");
    expect(a.testFilteredMix() == mix / 100.0f, "reset snaps the mix smoother to the parameter");
    expect(a.testCoefficientsFinite(), "reset leaves finite coefficients");
}

static void testSampleRatesAndExtremes() {
    const double rates[] = {44100.0, 48000.0, 88200.0, 96000.0};
    const int N = 256;
    for (double rate : rates) {
        ChorusDSPKernel k;
        k.init(2, rate);
        k.maximumFramesToRender = 512;
        k.setParameter(ChorusParamDelay, 30.0f);
        k.setParameter(ChorusParamRate, 20.0f);
        k.setParameter(ChorusParamDepth, 100.0f);
        k.setParameter(ChorusParamFeedback, 90.0f);
        k.setParameter(ChorusParamMix, 100.0f);
        std::vector<float> inL, inR;
        makeInput(inL, inR, N, rate);
        const int pattern[8] = {1, 7, 13, 63, 64, 65, 137, 9};
        Stereo host = renderBlocks(inL, inR, patternBlocks(N, pattern, 8), k);
        expect(finiteStereo(host), "max parameters at this sample rate stay finite");
        expect(k.testSamplingFrequency() == (int)rate, "tick records the host sample rate");
        expect(k.getParameter(ChorusParamDelay) == 30.f, "max delay is kept");
        expect(k.getParameter(ChorusParamRate) == 20.f, "max rate is kept");

        k.setParameter(ChorusParamDelay, 0.0f);
        k.setParameter(ChorusParamRate, 0.0f);
        k.setParameter(ChorusParamDepth, 0.0f);
        k.setParameter(ChorusParamFeedback, -90.0f);
        k.setParameter(ChorusParamMix, 0.0f);
        expect(k.getParameter(ChorusParamRate) == 0.2f, "0 Hz rate clamps to the parameter minimum");
        expect(k.getParameter(ChorusParamDelay) == 0.f, "minimum delay is kept");
        expect(k.getParameter(ChorusParamFeedback) == -90.f, "minimum feedback is kept");
        Stereo quiet = renderBlocks(inL, inR, {N}, k);
        expect(finiteStereo(quiet), "minimum parameters stay finite");

        k.setParameter(ChorusParamRate, std::numeric_limits<float>::quiet_NaN());
        k.setParameter(ChorusParamDelay, std::numeric_limits<float>::infinity());
        expect(k.getParameter(ChorusParamRate) == 0.2f, "NaN rate becomes the minimum");
        expect(k.getParameter(ChorusParamDelay) == 30.f, "+Inf delay clamps to the maximum");
        k.setParameter(ChorusParamDelay, -std::numeric_limits<float>::infinity());
        expect(k.getParameter(ChorusParamDelay) == 0.f, "-Inf delay clamps to the minimum");
        Stereo cleaned = renderBlocks(inL, inR, {65}, k);
        expect(finiteStereo(cleaned), "NaN and Inf parameters do not reach the output");
    }
}

static void testPresetEnumeration() {
    int firstCount = 0;
    int secondCount = 0;
    const ChorusFactoryPreset* first = chorusFactoryPresets(&firstCount);
    const ChorusFactoryPreset* second = chorusFactoryPresets(&secondCount);
    expect(first == second, "factory preset enumeration returns the cached table");
    expect(firstCount == secondCount && firstCount == 4, "factory preset count is stable");
    bool numbers[4] = {};
    for (int i = 0; i < firstCount; i++) {
        expect(first[i].name != nullptr && first[i].name[0] != '\0', "preset has a name");
        expect(first[i].number >= 0 && first[i].number < 4, "preset number is in range");
        numbers[first[i].number] = true;
        const ChorusFactoryPreset* found = chorusFactoryPresetWithNumber(first[i].number);
        expect(found == &first[i], "preset lookup returns the cached entry");
    }
    expect(numbers[0] && numbers[1] && numbers[2] && numbers[3], "preset numbers 0 through 3 are present");
    expect(chorusFactoryPresetWithNumber(99) == nullptr, "an unknown preset number is absent");

    ChorusDSPKernel k;
    setup(k);
    expect(k.applyFactoryPreset(0), "default preset applies");
    expect(k.getParameter(ChorusParamDelay) == 10.f, "default preset delay");
    expect(k.getParameter(ChorusParamRate) == 2.f, "default preset rate");
    expect(k.getParameter(ChorusParamMix) == 25.f, "default preset mix");
    expect(k.applyFactoryPreset(1), "Subtle preset applies");
    expect(k.getParameter(ChorusParamRate) == 0.45f, "Subtle preset rate");
    expect(k.applyFactoryPreset(3), "Ensemble preset applies");
    expect(k.getParameter(ChorusParamDepth) == 72.f, "Ensemble preset depth");
    expect(!k.applyFactoryPreset(99), "unknown preset does not apply");
    expect(k.getParameter(ChorusParamDepth) == 72.f, "rejected preset leaves parameters alone");
}

int main() {
    testPresetEnumeration();
    testOddBlocks();
    testEvents();
    testPastEventDoesNotReadPastBlock();
    testRejectsTooManyFrames();
    testMonoBuffer();
    testStateRoundTrip();
    testResetClearsState();
    testSampleRatesAndExtremes();
    if (g_fails) {
        std::fprintf(stderr, "%d checks failed\n", g_fails);
        return 1;
    }
    std::printf("all kernel block checks passed\n");
    return 0;
}
