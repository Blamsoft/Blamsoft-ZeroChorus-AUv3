#include <math.h>
#include <string.h>
#include "JukeboxTypes.h"
#include "circular.h"
#include "resample.h"

#define PI 3.14159265359

static inline int quickFloor(TJBox_Float32 value) {
	if (value < 0) {
		return (int)value - 1;
	}
	else {
		return (int)value;
	}
}

// kaiser
static unsigned int factorial(unsigned int x) {
	unsigned int accumulator;
	if (x <= 1) {
		return 1;
	}
	accumulator = x*factorial(x-1);
	return accumulator;
}

static TJBox_Float32 bessel(TJBox_Float32 x) {
	TJBox_Float32 y = 0;
	for (int k = 0; k < 10; k++) {
		y += powf(powf(x/2, (TJBox_Float32)k)/factorial((unsigned int)k), 2);
	}
	return y;
}

static TJBox_Float32 kaiser(int n, int M, int beta) {
	// see sasp/Kaiser_Window.html
	if (n > M/2) {
		return 0.0;
	}
	else {
		return bessel(beta*sqrtf(1 - powf((TJBox_Float32)n/((TJBox_Float32)M/2), 2)))/bessel((TJBox_Float32)beta);
	}
}

static TJBox_Float32 sinc(TJBox_Float32 x) {
	if (x == 0) {
		return 1;
	}
	else {
		return sinf((TJBox_Float32)PI*x)/((TJBox_Float32)PI*x);
	}
}

resample_t::resample_t(void) {
	int h_size = SAMPLES_PER_ZERO_CROSSING*NUMBER_OF_ZERO_CROSSINGS;
	h = new TJBox_Float32[h_size];
	create_window(NUMBER_OF_ZERO_CROSSINGS);
}

resample_t::~resample_t() {
	delete[] h;
}

void resample_t::create_window(int number_of_zero_crossings) {
	int h_size = SAMPLES_PER_ZERO_CROSSING*number_of_zero_crossings;
	int M = 2*h_size;
	int j = 0;
	for (TJBox_Float32 i = 0; i < number_of_zero_crossings; i += 1.0/SAMPLES_PER_ZERO_CROSSING) {
		h[j] = sinc(i)*kaiser(j, M, KAISER_BETA);
		//WriteDebug("w[%d] = %f, M = %d\n", j, h[j], M);
		j++;
	}
}

int resample_t::ccrma(int system_sample_rate,
					  circular_buffer_t *input,  
					  circular_buffer_t *output, 
					  TJBox_Float32 in_size,
					  TJBox_Float32 out_size,
					  TJBox_Float32 rho,
					  bool strict,
					  TJBox_Float32 *index_TJBox_Float32) {
	// ccrma.stanford.edu/~jos/resample
	int type;
	if (rho >= 1.0) {
		type = up;
	}
	else {
		type = down;
	}
	int h_size = SAMPLES_PER_ZERO_CROSSING*NUMBER_OF_ZERO_CROSSINGS;
	// receive the index
	TJBox_Float32 i_TJBox_Float32 = *index_TJBox_Float32;	
	// rho compensation
	if ((in_size - i_TJBox_Float32)*rho <= (out_size - 1) && strict == true) {
		//WriteDebug("Need more samples! %f, %d\n", (in_size - 0.5 - i_TJBox_Float32)*rho, out_size);
		rho = (out_size - (TJBox_Float32)0.999)/(in_size - i_TJBox_Float32);
	}
	else if ((i_TJBox_Float32 + out_size/rho - in_size) <= -2 && strict == true) {
		//WriteDebug("Need less samples! %f\n", (i_TJBox_Float32 + out_size/rho - in_size));
		rho = out_size/((TJBox_Float32)-1.999 - i_TJBox_Float32 + in_size);
	}
	if (system_sample_rate) {
	}
	TJBox_Float32 B = 2*20000*rho/system_sample_rate;
	TJBox_Float32 l_TJBox_Float32_incr;
	if (type == down) { // down
		l_TJBox_Float32_incr = B*SAMPLES_PER_ZERO_CROSSING;
	}
	else { // up
		l_TJBox_Float32_incr = SAMPLES_PER_ZERO_CROSSING;
	}
	// latency calculation
	int k_max;
	if (type == down) { // down
		k_max = (int)ceilf((TJBox_Float32)NUMBER_OF_ZERO_CROSSINGS/B);
	}
	else { // up
		k_max = NUMBER_OF_ZERO_CROSSINGS;
	}
	// process
	int j = 0;
	while (i_TJBox_Float32 < in_size && j < out_size) {
		int i_int = quickFloor(i_TJBox_Float32);
		TJBox_Float32 P = i_TJBox_Float32 - i_int;
		// left side convolution
		TJBox_Float32 l_TJBox_Float32;
		if (type == down) { // down
			TJBox_Float32 Pp = B*P;
			l_TJBox_Float32 = Pp*SAMPLES_PER_ZERO_CROSSING;
		}
		else { // up
			l_TJBox_Float32 = P*SAMPLES_PER_ZERO_CROSSING;
		}
		TJBox_Float32 sum = 0.0;
		int k = 0;
		while (l_TJBox_Float32 < h_size) {
			#if BLAM_DEBUG
			if (l_TJBox_Float32 < 0) {
				WriteDebug("Error: Optimization of floor\n");
			}
			#endif
			int l_int = (int)l_TJBox_Float32; // Always positive - floor(l_TJBox_Float32);
			TJBox_Float32 eta = l_TJBox_Float32 - l_int;
			TJBox_Float32 diff;
			if (l_int+1 == h_size) {
				diff = 0.0f - h[l_int];
			}
			else {
				diff = h[l_int+1] - h[l_int];
			}
			#if BLAM_DEBUG
			if (l_int+1 > h_size) {
				WriteDebug("Bad h access: %d\n", l_int+1);
			}
			#endif
			sum += input->readSample(i_int-k-k_max)*(h[l_int] + eta*diff);
			k++;
			l_TJBox_Float32 += l_TJBox_Float32_incr;
		}
		// right side convolution
		if (type == down) {
			TJBox_Float32 Pp = B*(1 - P);
			l_TJBox_Float32 = Pp*SAMPLES_PER_ZERO_CROSSING;
		}
		else { // up
			P = 1 - P;
			l_TJBox_Float32 = P*SAMPLES_PER_ZERO_CROSSING;
		}
		k = 0;
		while (l_TJBox_Float32 < h_size) {
			#if BLAM_DEBUG
			if (l_TJBox_Float32 < 0) {
				WriteDebug("Error: Optimization of floor\n");
			}
			#endif
			int l_int = (int)l_TJBox_Float32; // Always positive - floor(l_TJBox_Float32);
			TJBox_Float32 eta = l_TJBox_Float32 - l_int;
			TJBox_Float32 diff;
			if (l_int+1 == h_size) {
				diff = 0.0f - h[l_int];
			}
			else {
				diff = h[l_int+1] - h[l_int];
			}
			#if BLAM_DEBUG
			if (l_int+1 > h_size) {
				WriteDebug("Bad h access: %d\n", l_int+1);
			}
			#endif
			sum += input->readSample(i_int+1+k-k_max)*(h[l_int] + eta*diff);
			k++;
			l_TJBox_Float32 += l_TJBox_Float32_incr;
		}
		if (type == down) { // down
			output->pushSample(sum*B);
		}
		else { // up
			output->pushSample(sum);
		}
		i_TJBox_Float32 += 1/rho;
		j++;
	}
	i_TJBox_Float32 -= in_size;
	input->moveTail((int)in_size);
	// store the index
	*index_TJBox_Float32 = i_TJBox_Float32;
	return j;
}

static inline TJBox_Float32 lagrange(TJBox_Float32 delta, int N, int n) {
	TJBox_Float32 h = 1.0;
	for (int k = 0; k <= N; k++) {
		if (k != n) {
			h *= (delta-k)/(n-k);
		}
	}
	return h;
}

int resample_t::pirp(circular_buffer_t *input,  
					 circular_buffer_t *output, 
					 TJBox_Float32 in_size,
					 TJBox_Float32 out_size,
					 int order,
					 TJBox_Float32 rho, 
					 bool strict,
					 TJBox_Float32 *index_TJBox_Float32) {
	// receive the index
	TJBox_Float32 i_TJBox_Float32 = *index_TJBox_Float32;
	// process
	int j = 0;
	TJBox_Float32 loop_test = 0.0;
	if (order % 2 == 0) { // even order
		loop_test = in_size - (TJBox_Float32)0.5;
	}
	else { // odd order
		loop_test = (TJBox_Float32)in_size;
	}
	if ((loop_test - i_TJBox_Float32)*rho <= (out_size - 1) && strict == true) {
		//WriteDebug("Need more samples! %f, %d\n", (in_size - 0.5 - i_TJBox_Float32)*rho, out_size);
		rho = (out_size - (TJBox_Float32)0.999)/(loop_test - i_TJBox_Float32);
	}
	else if ((i_TJBox_Float32 + out_size/rho - in_size) <= -2 && strict == true) {
		//WriteDebug("Need less samples! %f\n", (i_TJBox_Float32 + out_size/rho - in_size));
		rho = out_size/((TJBox_Float32)-1.999 - i_TJBox_Float32 + in_size);
	}
	while (i_TJBox_Float32 < loop_test && j < out_size) {
		TJBox_Float32 delta = 0.0;
		int i_int;
		if (order % 2 == 0) { // even order
			i_int = quickFloor(i_TJBox_Float32+(TJBox_Float32)0.5); // round
			TJBox_Float32 eta = i_int - i_TJBox_Float32;
			delta = order/2 + eta;
		}
		else { // odd order
			i_int = quickFloor(i_TJBox_Float32); // floor
			delta = ceilf((TJBox_Float32)order/2) - i_TJBox_Float32 + i_int;
		}
		TJBox_Float32 out_sample = 0.0;
		TJBox_Float32 h_pirp[MAX_ORDER+1];
		for (int n = 0; n < order+1; n++) {
			h_pirp[n] = lagrange(delta, order, n);
			out_sample += input->readSample(i_int-n)*h_pirp[n];
		}
		output->pushSample(out_sample);
		i_TJBox_Float32 += 1/rho;
		j++;
		#if BLAM_DEBUG
		if (i_int >= in_size) {
			WriteDebug("Woah! i_int = %d\n", i_int);
		}
		#endif
	}
	//while (j < out_size && strict == true) {
	//	WriteDebug("Stop Gap! in_size = %f\n", in_size);
	//	output->pushSample(output->readSample(-1));
	//	j++;
	//}
	i_TJBox_Float32 -= in_size;
	input->moveTail((int)in_size);
	// store the index
	*index_TJBox_Float32 = i_TJBox_Float32;
	return j;
}