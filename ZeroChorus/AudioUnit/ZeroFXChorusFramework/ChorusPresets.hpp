#ifndef ChorusPresets_hpp
#define ChorusPresets_hpp

// Factory presets for Zero Chorus. The table is a function-local static so
// every caller, including the audio unit's cached AUAudioUnitPreset list,
// sees the same addresses and the same numbers for the life of the process.
// GarageBand matches a saved preset by number; those numbers must not change.
//
// Delay is milliseconds (0..30), rate is hertz (0.2..20), depth and mix are
// percent (0..100), feedback is percent (-90..90). Default matches the
// values assigned in AUv3Chorus's initializer, which 1.2.0 songs already use.

struct ChorusFactoryPreset {
    const char *name;
    int number;
    float delay;
    float rate;
    float depth;
    float feedback;
    float mix;
};

inline const ChorusFactoryPreset *chorusFactoryPresets(int *count) {
    static const ChorusFactoryPreset table[] = {
        { "Default", 0, 10.0f, 2.0f, 10.0f, 0.0f, 25.0f },
        { "Subtle", 1, 7.0f, 0.45f, 12.0f, 0.0f, 18.0f },
        { "Lush", 2, 16.0f, 0.7f, 42.0f, 18.0f, 48.0f },
        { "Ensemble", 3, 24.0f, 1.3f, 72.0f, 28.0f, 62.0f },
    };
    static const ChorusFactoryPreset *cached = table;
    if (count) {
        *count = (int)(sizeof(table) / sizeof(table[0]));
    }
    return cached;
}

inline const ChorusFactoryPreset *chorusFactoryPresetWithNumber(int number) {
    int count = 0;
    const ChorusFactoryPreset *presets = chorusFactoryPresets(&count);
    for (int i = 0; i < count; ++i) {
        if (presets[i].number == number) {
            return &presets[i];
        }
    }
    return 0;
}

#endif
