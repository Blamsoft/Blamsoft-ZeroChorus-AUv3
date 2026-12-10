#include <string.h>
#include "JukeboxTypes.h"
#include "circular.h"

circular_buffer_t::circular_buffer_t(bool large) :
	head(0),
	tail(0) {
	if (large) {
		buffer_size = 1048576;
		samples = new TJBox_Float32[1048576];
	}
	else {
		buffer_size = 4096;
		samples = new TJBox_Float32[4096];
	}
	for (int i = 0; i < buffer_size; i++) {
		samples[i] = 0;
	}
}

circular_buffer_t::~circular_buffer_t() {
	delete[] samples;
}


