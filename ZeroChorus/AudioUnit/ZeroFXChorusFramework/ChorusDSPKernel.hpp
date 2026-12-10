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
		nyquist = 0.5 * sampleRate;
		inverseNyquist = 1.0 / nyquist;
	}
	
	void reset() {
        state->reset();
	}
	
	void setParameter(AUParameterAddress address, AUValue value) {
        switch (address) {
            case ChorusParamDelay:
                delayRamper.set(clamp(value, 0.0f, 30.0f));
                break;
            case ChorusParamRate:
                rateRamper.set(clamp(value, 0.2f, 20.0f));
                break;
            case ChorusParamDepth:
                depthRamper.set(clamp(value, 0.0f, 100.0f));
                break;
            case ChorusParamFeedback:
                feedbackRamper.set(clamp(value, -90.0f, 90.0f));
                break;
            case ChorusParamMix:
                mixRamper.set(clamp(value, 0.0f, 100.0f));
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
                delayRamper.startRamp(clamp(value, 0.0f, 30.0f), duration);
                break;
            case ChorusParamRate:
                rateRamper.startRamp(clamp(value, 0.2f, 20.0f), duration);
                break;
            case ChorusParamDepth:
                depthRamper.startRamp(clamp(value, 0.0f, 100.0f), duration);
                break;
            case ChorusParamFeedback:
                feedbackRamper.startRamp(clamp(value, -90.0f, 90.0f), duration);
                break;
            case ChorusParamMix:
                mixRamper.startRamp(clamp(value, 0.0f, 100.0f), duration);
                break;
		}
	}
	
	void setBuffers(AudioBufferList* inBufferList, AudioBufferList* outBufferList) {
		inBufferListPtr = inBufferList;
		outBufferListPtr = outBufferList;
	}
	
	void process(AUAudioFrameCount frameCount, AUAudioFrameCount bufferOffset) override {
        
        // For each sample.
		for (int frameIndex = 0; frameIndex < frameCount; ++frameIndex) {
            double delay = double(delayRamper.getStep());
            double rate = double(rateRamper.getStep());
            double depth = double(depthRamper.getStep());
            double feedback = double(feedbackRamper.getStep());
            double mix = double(mixRamper.getStep());
            
            properties->chorus_delay_value = delay;
            properties->chorus_rate_value = rate;
            properties->chorus_depth_filtered = depth/100;
            properties->chorus_feedback_value = feedback;
            properties->chorus_mix_filtered = mix/100;
            
            int frameOffset = int(frameIndex + bufferOffset);
			
            float samples[2] = {0.0, 0.0};
			samples[0] = *((float*)inBufferListPtr->mBuffers[0].mData  + frameOffset);
            samples[1] = *((float*)inBufferListPtr->mBuffers[1].mData  + frameOffset);
            state->tick(sampleRate, samples);
            float* out_l = (float*)outBufferListPtr->mBuffers[0].mData + frameOffset;
            float* out_r = (float*)outBufferListPtr->mBuffers[1].mData + frameOffset;
            *out_l = samples[0];
            *out_r = samples[1];
		}
	}
	
    // MARK: Member Variables

private:
    data_t *properties;
	chorus_t *state;
	
	float sampleRate = 44100.0;
	float nyquist = 0.5 * sampleRate;
	float inverseNyquist = 1.0 / nyquist;
	
	AudioBufferList* inBufferListPtr = nullptr;
	AudioBufferList* outBufferListPtr = nullptr;

public:

	// Parameters.
    ParameterRamper delayRamper = 0.0;
    ParameterRamper rateRamper = 0.0;
    ParameterRamper depthRamper = 0.0;
    ParameterRamper feedbackRamper = 0.0;
    ParameterRamper mixRamper = 0.0;
};

#endif /* FilterDSPKernel_hpp */
