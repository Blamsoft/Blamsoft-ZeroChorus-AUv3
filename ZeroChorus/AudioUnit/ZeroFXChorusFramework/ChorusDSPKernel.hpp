/*
	<samplecode>
		<abstract>
			A DSPKernel subclass implementing the realtime signal processing portion of the Chorus audio unit.
		</abstract>
	</samplecode>
*/

#ifndef FilterDSPKernel_hpp
#define FilterDSPKernel_hpp

#import "JukeboxTypes.h"
#import "simd.h"
#import "chorus.h"
#import "ChorusPresets.hpp"
#import "DSPKernel.hpp"
#import "ParameterRamper.hpp"

static inline float convertBadValuesToZero(float x) {
	/*
		Eliminate denormals, not-a-numbers, and infinities.
		Denormals will fail the first test (absx > 1e-15), infinities will fail 
        the second test (absx < 1e15), and NaNs will fail both tests. Zero will
        also fail both tests, but since it will get set to zero that is OK.
	*/
		
	float absx = fabs(x);

    if (absx > 1e-15 && absx < 1e15) {
		return x;
	}

    return 0.0;
}

enum {
    ChorusParamDelay = 0,
    ChorusParamRate,
    ChorusParamDepth,
    ChorusParamFeedback,
    ChorusParamMix,
};

static inline double squared(double x) {
    return x * x;
}

static inline float finiteParameter(float value, float low, float high) {
	// std::min/std::max keep a NaN. A parameter event of NaN or Inf must not
	// reach the delay line or the LFO.
	if (!(value >= low)) {
		return low;
	}
	if (value > high) {
		return high;
	}
	return value;
}

/*
	FilterDSPKernel
	Performs our filter signal processing.
	As a non-ObjC class, this is safe to use from render thread.
*/
class ChorusDSPKernel : public DSPKernel {
public:
    // MARK: Types
	struct FilterState {
		float x1 = 0.0;
		float x2 = 0.0;
		float y1 = 0.0;
		float y2 = 0.0;
		
		void clear() {
			x1 = 0.0;
			x2 = 0.0;
			y1 = 0.0;
			y2 = 0.0;
		}

		void convertBadStateValuesToZero() {
			/*
				These filters work by feedback. If an infinity or NaN should come 
                into the filter input, the feedback variables can become infinity 
                or NaN which will cause the filter to stop operating. This function
                clears out any bad numbers in the feedback variables.
			*/
			x1 = convertBadValuesToZero(x1);
			x2 = convertBadValuesToZero(x2);
			y1 = convertBadValuesToZero(y1);
			y2 = convertBadValuesToZero(y2);
		}
	};
	
    // MARK: Member Functions

    ChorusDSPKernel() {
        properties = new data_t();
        state = new chorus_t(properties);
    }

    ~ChorusDSPKernel() {
        delete properties;
        delete state;
    }
	
	void init(int channelCount, double inSampleRate) {
		sampleRate = float(inSampleRate);
		if (!(sampleRate >= 1.0f)) {
			sampleRate = 44100.0f;
		}
		nyquist = 0.5 * sampleRate;
		inverseNyquist = 1.0 / nyquist;
	}
	
	void reset() {
        // Ramp goals are the parameter values. reset() must not put them back
        // to zero or retune the smoother as if the host were still at 44100.
        properties->chorus_delay_value = delayRamper.goal();
        properties->chorus_rate_value = rateRamper.goal();
        properties->chorus_depth_filtered = depthRamper.goal() / 100.0f;
        properties->chorus_feedback_value = feedbackRamper.goal();
        properties->chorus_mix_filtered = mixRamper.goal() / 100.0f;
        state->reset((int)sampleRate);
        exceededMaximumFrames = false;
	}
	
	void setParameter(AUParameterAddress address, AUValue value) {
        switch (address) {
            case ChorusParamDelay:
                delayRamper.set(finiteParameter(value, 0.0f, 30.0f));
                break;
            case ChorusParamRate:
                rateRamper.set(finiteParameter(value, 0.2f, 20.0f));
                break;
            case ChorusParamDepth:
                depthRamper.set(finiteParameter(value, 0.0f, 100.0f));
                break;
            case ChorusParamFeedback:
                feedbackRamper.set(finiteParameter(value, -90.0f, 90.0f));
                break;
            case ChorusParamMix:
                mixRamper.set(finiteParameter(value, 0.0f, 100.0f));
                break;
        }
	}

	AUValue getParameter(AUParameterAddress address) {
        // Return the goal. It is not thread safe to return the ramping value.
        switch (address) {
            case ChorusParamDelay:
                return delayRamper.goal();
            case ChorusParamRate:
                return rateRamper.goal();
            case ChorusParamDepth:
                return depthRamper.goal();
            case ChorusParamFeedback:
                return feedbackRamper.goal();
            case ChorusParamMix:
                return mixRamper.goal();
				
			default: return 0.0f;
        }
	}

	void startRamp(AUParameterAddress address, AUValue value, AUAudioFrameCount duration) override {
        switch (address) {
            case ChorusParamDelay:
                delayRamper.startRamp(finiteParameter(value, 0.0f, 30.0f), duration);
                break;
            case ChorusParamRate:
                rateRamper.startRamp(finiteParameter(value, 0.2f, 20.0f), duration);
                break;
            case ChorusParamDepth:
                depthRamper.startRamp(finiteParameter(value, 0.0f, 100.0f), duration);
                break;
            case ChorusParamFeedback:
                feedbackRamper.startRamp(finiteParameter(value, -90.0f, 90.0f), duration);
                break;
            case ChorusParamMix:
                mixRamper.startRamp(finiteParameter(value, 0.0f, 100.0f), duration);
                break;
		}
	}
	
	void setBuffers(AudioBufferList* inBufferList, AudioBufferList* outBufferList) {
		inBufferListPtr = inBufferList;
		outBufferListPtr = outBufferList;
	}
	
	void process(AUAudioFrameCount frameCount, AUAudioFrameCount bufferOffset) override {
        if (!prepareRender(frameCount)) {
            return;
        }
        renderRange(frameCount, bufferOffset);
	}

    void processWithEvents(AudioTimeStamp const *timestamp, AUAudioFrameCount frameCount, AURenderEvent const *events) {
        if (!prepareRender(frameCount)) {
            return;
        }
        // The base implementation splits at each parameter event. Splits are
        // not multiples of 64, and the DSP reads one sample at a time, so an
        // odd split must not drop, repeat, or read past the block.
        DSPKernel::processWithEvents(timestamp, frameCount, events);
    }

    struct ParameterState {
        float delay;
        float rate;
        float depth;
        float feedback;
        float mix;
        int presetNumber;
    };

    ParameterState captureParameterState() const {
        ParameterState captured;
        captured.delay = delayRamper.goal();
        captured.rate = rateRamper.goal();
        captured.depth = depthRamper.goal();
        captured.feedback = feedbackRamper.goal();
        captured.mix = mixRamper.goal();
        captured.presetNumber = selectedPresetNumber;
        return captured;
    }

    void restoreParameterState(const ParameterState &captured) {
        setParameter(ChorusParamDelay, captured.delay);
        setParameter(ChorusParamRate, captured.rate);
        setParameter(ChorusParamDepth, captured.depth);
        setParameter(ChorusParamFeedback, captured.feedback);
        setParameter(ChorusParamMix, captured.mix);
        selectedPresetNumber = captured.presetNumber;
    }

    bool applyFactoryPreset(int number) {
        const ChorusFactoryPreset *preset = chorusFactoryPresetWithNumber(number);
        if (!preset) {
            return false;
        }
        setParameter(ChorusParamDelay, preset->delay);
        setParameter(ChorusParamRate, preset->rate);
        setParameter(ChorusParamDepth, preset->depth);
        setParameter(ChorusParamFeedback, preset->feedback);
        setParameter(ChorusParamMix, preset->mix);
        selectedPresetNumber = number;
        return true;
    }

private:
    bool prepareRender(AUAudioFrameCount frameCount) {
        if (inBufferListPtr == nullptr || outBufferListPtr == nullptr || frameCount > maximumFramesToRender) {
            exceededMaximumFrames = true;
            return false;
        }
        exceededMaximumFrames = false;
        return true;
    }

    void renderRange(AUAudioFrameCount frameCount, AUAudioFrameCount bufferOffset) {
        float *inL = (float *)inBufferListPtr->mBuffers[0].mData + bufferOffset;
        float *inR = inL;
        if (inBufferListPtr->mNumberBuffers > 1 && inBufferListPtr->mBuffers[1].mData != nullptr) {
            inR = (float *)inBufferListPtr->mBuffers[1].mData + bufferOffset;
        }
        float *outL = (float *)outBufferListPtr->mBuffers[0].mData + bufferOffset;
        float *outR = outL;
        bool stereoOut = false;
        if (outBufferListPtr->mNumberBuffers > 1 && outBufferListPtr->mBuffers[1].mData != nullptr) {
            outR = (float *)outBufferListPtr->mBuffers[1].mData + bufferOffset;
            stereoOut = true;
        }

        // One sample at a time. The 64-sample divider only refreshes the
        // smoothed coefficients; it is not a render quanta, so a 1-sample or
        // 7-sample block consumes exactly that many inputs.
        for (AUAudioFrameCount frameIndex = 0; frameIndex < frameCount; ++frameIndex) {
            double delay = double(delayRamper.getStep());
            double rate = double(rateRamper.getStep());
            double depth = double(depthRamper.getStep());
            double feedback = double(feedbackRamper.getStep());
            double mix = double(mixRamper.getStep());

            properties->chorus_delay_value = delay;
            properties->chorus_rate_value = rate;
            properties->chorus_depth_filtered = depth / 100.0;
            properties->chorus_feedback_value = feedback;
            properties->chorus_mix_filtered = mix / 100.0;

            float samples[2];
            samples[0] = inL[frameIndex];
            samples[1] = inR[frameIndex];
            state->tick(sampleRate, samples);
            outL[frameIndex] = samples[0];
            if (stereoOut) {
                outR[frameIndex] = samples[1];
            }
        }
    }

public:
	
    // MARK: Member Variables

private:
    data_t *properties;
	chorus_t *state;
	
	float sampleRate = 44100.0;
	float nyquist = 0.5 * sampleRate;
	float inverseNyquist = 1.0 / nyquist;
	
	AudioBufferList* inBufferListPtr = nullptr;
	AudioBufferList* outBufferListPtr = nullptr;
    bool exceededMaximumFrames = false;
    int selectedPresetNumber = -1;

public:
    AUAudioFrameCount maximumFramesToRender = 512;

	// Parameters. Factory goals match AUv3Chorus's initializer (1.2.0).
    ParameterRamper delayRamper = 10.0;
    ParameterRamper rateRamper = 2.0;
    ParameterRamper depthRamper = 10.0;
    ParameterRamper feedbackRamper = 0.0;
    ParameterRamper mixRamper = 25.0;

#ifdef KERNEL_TEST
    int testSamplingFrequency() const { return state->samplingFrequency(); }
    float testSampleRate() const { return sampleRate; }
    float testDelayEnergy() const { return state->delayEnergy(); }
    float testFilterEnergy() const { return state->filterEnergy(); }
    float testLfoPhase() const { return state->lfoPhase(); }
    int testSilenceCounter() const { return state->silenceCounter(); }
    int testUpdateCounter() const { return state->updateCounter(); }
    float testFilteredMix() const { return state->filteredMix(); }
    float testSmootherCoeff() const { return state->smootherCoeff(); }
    bool testCoefficientsFinite() const { return state->coefficientsFinite(); }
    bool testExceeded() const { return exceededMaximumFrames; }
#endif
};

#endif /* FilterDSPKernel_hpp */
