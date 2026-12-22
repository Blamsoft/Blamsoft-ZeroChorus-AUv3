/*
	Copyright (C) 2015 Apple Inc. All Rights Reserved.
	See LICENSE.txt for this sample’s licensing information
	
	Abstract:
	Utility code to manage scheduled parameters in an audio unit implementation.
*/
#import "DSPKernel.hpp"

void DSPKernel::handleOneEvent(AURenderEvent const *event) {
	switch (event->head.eventType) {
		case AURenderEventParameter:
		case AURenderEventParameterRamp: {
			AUParameterEvent const& paramEvent = event->parameter;
			
			startRamp(paramEvent.parameterAddress, paramEvent.value, paramEvent.rampDurationSampleFrames);
			break;
		}
			
		case AURenderEventMIDI:
			handleMIDIEvent(event->MIDI);
			break;
		
		default:
			break;
	}
}

void DSPKernel::performAllSimultaneousEvents(AUEventSampleTime now, AURenderEvent const *&event) {
	// Consume every event that is due, including ones stamped before `now`.
	// The previous loop only continued while the stamp was exactly `now`, so a
	// stamp earlier than the buffer made (eventTime - now) wrap to a huge
	// unsigned frame count and process() read past the input.
	while (event && event->head.eventSampleTime <= now) {
		handleOneEvent(event);
		event = event->head.next;
	}
}

/**
	This function handles the event list processing and rendering loop for you.
	Call it inside your internalRenderBlock.
*/
void DSPKernel::processWithEvents(AudioTimeStamp const *timestamp, AUAudioFrameCount frameCount, AURenderEvent const *events) {

	AUEventSampleTime now = AUEventSampleTime(timestamp->mSampleTime);
	AUAudioFrameCount framesRemaining = frameCount;
	AURenderEvent const *event = events;
	
	while (framesRemaining > 0) {
		// If there are no more events, we can process the entire remaining segment and exit.
		if (event == nullptr) {
			AUAudioFrameCount const bufferOffset = frameCount - framesRemaining;
			process(framesRemaining, bufferOffset);
			return;
		}

		// Never ask process() for more frames than this render still owns.
		// A parameter event may split the block at any sample, including
		// sample 0 and sample counts that are not multiples of 64.
		AUAudioFrameCount framesThisSegment = 0;
		if (event->head.eventSampleTime > now) {
			AUEventSampleTime delta = event->head.eventSampleTime - now;
			if (delta > (AUEventSampleTime)framesRemaining) {
				delta = (AUEventSampleTime)framesRemaining;
			}
			framesThisSegment = (AUAudioFrameCount)delta;
		}

		if (framesThisSegment > 0) {
			AUAudioFrameCount const bufferOffset = frameCount - framesRemaining;
			process(framesThisSegment, bufferOffset);

			framesRemaining -= framesThisSegment;
			now += AUEventSampleTime(framesThisSegment);
		}

		performAllSimultaneousEvents(now, event);
	}
}
