#include <string.h>
#include "JukeboxTypes.h"
#include "circular.h"

void circular_buffer_t::init(int sampleCount) {
	if (sampleCount < 4) {
		sampleCount = 4;
	}
	buffer_size = sampleCount;
	head = 0;
	tail = 0;
	samples = new TJBox_Float32[buffer_size];
	memset(samples, 0, (unsigned long)buffer_size * sizeof(TJBox_Float32));
}

circular_buffer_t::circular_buffer_t(bool large) {
	init(large ? 1048576 : 4096);
}

circular_buffer_t::circular_buffer_t(int sampleCount) {
	init(sampleCount);
}

float circular_buffer_t::energy() const {
	float energy = 0.0f;
	for (int i = 0; i < buffer_size; i++) {
		float sample = samples[i];
		if (sample < 0.0f) {
			sample = -sample;
		}
		energy += sample;
	}
	return energy;
}

circular_buffer_t::~circular_buffer_t() {
	delete[] samples;
}


