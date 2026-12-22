// Host-free stand-in for the AudioToolbox types the DSP kernel touches.
// Layout matches the fields the kernel and DSPKernel.mm actually read.

#ifndef ZEROCHORUS_TEST_AUDIOTOOLBOX_H
#define ZEROCHORUS_TEST_AUDIOTOOLBOX_H

#include <stdint.h>
#include <stddef.h>

typedef uint32_t UInt32;
typedef int32_t SInt32;
typedef int64_t SInt64;
typedef uint8_t UInt8;

typedef UInt32 AUAudioFrameCount;
typedef uint64_t AUParameterAddress;
typedef float AUValue;
typedef SInt64 AUEventSampleTime;

typedef struct AudioBuffer {
    UInt32 mNumberChannels;
    UInt32 mDataByteSize;
    void *mData;
} AudioBuffer;

typedef struct AudioBufferList {
    UInt32 mNumberBuffers;
    AudioBuffer mBuffers[2];
} AudioBufferList;

typedef struct AudioTimeStamp {
    double mSampleTime;
    double mHostTime;
    double mRateScalar;
    UInt32 mWordClockTime;
    UInt32 mSMPTETime[4];
    UInt32 mFlags;
    UInt32 mReserved;
} AudioTimeStamp;

typedef enum AURenderEventType {
    AURenderEventParameter = 1,
    AURenderEventParameterRamp = 2,
    AURenderEventMIDI = 8,
    AURenderEventMIDISysEx = 9
} AURenderEventType;

typedef struct AURenderEvent AURenderEvent;

typedef struct AURenderEventHeader {
    AURenderEvent *next;
    AUEventSampleTime eventSampleTime;
    AURenderEventType eventType;
    UInt8 reserved;
} AURenderEventHeader;

typedef struct AUParameterEvent {
    AURenderEventHeader head;
    AUParameterAddress parameterAddress;
    AUValue value;
    AUAudioFrameCount rampDurationSampleFrames;
} AUParameterEvent;

typedef struct AUMIDIEvent {
    AURenderEventHeader head;
    UInt8 length;
    UInt8 midiData[3];
} AUMIDIEvent;

struct AURenderEvent {
    union {
        AURenderEventHeader head;
        AUParameterEvent parameter;
        AUMIDIEvent MIDI;
    };
};

#endif
