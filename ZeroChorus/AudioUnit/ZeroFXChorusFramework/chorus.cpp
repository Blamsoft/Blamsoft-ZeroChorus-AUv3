#include <math.h>
#include <string.h>
#include "JukeboxTypes.h"
#include "circular.h"
#include "simd.h"
#include "chorus.h"
#include "vcf.h"

#define my_fabs(a) (((a) < 0) ? -(a) : (a))

static float clampRange(float value, float low, float high) {
	// NaN fails the first comparison and becomes the low end, so a bad
	// parameter cannot reach the delay or the LFO.
	if (!(value >= low)) {
		return low;
	}
	if (value > high) {
		return high;
	}
	return value;
}

static bool finiteValue(float value) {
	return value == value && value < 1.0e20f && value > -1.0e20f;
}

static bool finite4(float4x32 value) {
	return finiteValue(value[0]) && finiteValue(value[1]) && finiteValue(value[2]) && finiteValue(value[3]);
}

chorus_t::chorus_t(data_t const *const properties_init) :
	silence_counter(44100),
	update_counter(0),
	system_sample_rate_prev(0),
	lfo_x(0.0),
	chorus_enable_prev(false),
	chorus_rate_value(2.0f),
	properties(properties_init) {
	// 30 ms at 192 kHz with depth at 100% reaches about 11520 samples.
	// The old 4096-sample line wrapped that read at 88.2 and 96 kHz.
	delay_line_l = new circular_buffer_t(16384);
	delay_line_r = new circular_buffer_t(16384);
	vcf_l = new vcf_t();
	vcf_r = new vcf_t();
	velocity = 0;
	random = 0.0;
	note_number = 0;
	voice = 0;
	float4x32 zeros = {0.0f, 0.0f, 0.0f, 0.0f};
	values = zeros;
	values_filtered = zeros;
	// 44.1 kHz smoother. reset() and the first tick retune it to the host rate.
	float4x32 iir_new_init = {0.01f, 0.01f, 0.01f, 0.01f};
	float4x32 iir_old_init = {0.99f, 0.99f, 0.99f, 0.99f};
	iir_new_vec = iir_new_init;
	iir_old_vec = iir_old_init;
}

chorus_t::~chorus_t() {
	delete delay_line_l;
	delete delay_line_r;
	delete vcf_l;
	delete vcf_r;
}

inline TJBox_Float32 chorus_t::triangle_sample(TJBox_Float32 x) {
	TJBox_Float32 waveform = 0.0;
	if (x < 0.25) {
		// going up
		TJBox_Float32 t = x/(0.25f);
		waveform = t;
	}
	else if (x < 0.5) {
		// going down
		TJBox_Float32 t = (x - 0.25f)/0.25f;
		waveform = 1.0f - t;
	}
	else if (x < 0.75f) {
		// going down
		TJBox_Float32 t = (x - 0.5f)/0.25f;
		waveform = -t;
	}
	else {
		TJBox_Float32 t = (x - 0.75f)/0.25f;
		// going up
		waveform = -1.0f + t;
	}
	return waveform;
}

void chorus_t::set_smoother(int system_sample_rate) {
	// Same coefficient the 1.2.0 tick computed: 0.01 at 44100, and proportional
	// to the host rate. Clamped so an extreme rate cannot make the one-pole unstable.
	TJBox_Float32 iir_new = 0.01f * (TJBox_Float32)system_sample_rate / 44100.0f;
	if (!(iir_new > 0.0f)) {
		iir_new = 0.01f;
	}
	else if (iir_new > 0.5f) {
		iir_new = 0.5f;
	}
	float4x32 iir_new_vec_tmp = {iir_new, iir_new, iir_new, iir_new};
	iir_new_vec = iir_new_vec_tmp;
	float4x32 ones = {1.0f, 1.0f, 1.0f, 1.0f};
	iir_old_vec = ones - iir_new_vec;
}

void chorus_t::capture_properties(int system_sample_rate) {
	values[CHORUS_DELAY_VALUE] = clampRange(properties->chorus_delay_value, 0.0f, 30.0f);
	chorus_rate_value = clampRange(properties->chorus_rate_value, 0.2f, 20.0f);
	values[CHORUS_DEPTH_VALUE] = clampRange(properties->chorus_depth_filtered, 0.0f, 1.0f);
	values[CHORUS_FEEDBACK_VALUE] = clampRange(properties->chorus_feedback_value, -90.0f, 90.0f);
	values[CHORUS_MIX_VALUE] = clampRange(properties->chorus_mix_filtered, 0.0f, 1.0f);
	set_smoother(system_sample_rate);
}

void chorus_t::reset(int system_sample_rate) {
	if (system_sample_rate < 1) {
		system_sample_rate = 44100;
	}
	delay_line_l->clear();
	delay_line_r->clear();
	vcf_l->reset();
	vcf_r->reset();
	lfo_x = 0.0f;
	silence_counter = 44100;
	update_counter = 0;
	velocity = 0;
	random = 0.0f;
	note_number = 0;
	voice = 0;
	chorus_enable_prev = properties->chorus_enable != 0;
	// Snap the coefficient cache to the current parameter goals at this rate.
	// Leaving values_filtered and the LFO where they were kept a stopped
	// transport's tail, and rebuilding the smoother at 44100 would be wrong
	// once the host was already running at another rate.
	capture_properties(system_sample_rate);
	values_filtered = values;
	system_sample_rate_prev = system_sample_rate;
}

float chorus_t::delayEnergy() const {
	return delay_line_l->energy() + delay_line_r->energy();
}

float chorus_t::filterEnergy() const {
	return vcf_l->stateEnergy() + vcf_r->stateEnergy();
}

bool chorus_t::coefficientsFinite() const {
	return finite4(iir_new_vec) && finite4(iir_old_vec) && finite4(values) && finite4(values_filtered)
		&& finiteValue(chorus_rate_value) && finiteValue(lfo_x);
}

// Dimension-D Style Chorus
// www.willpirkle.com/fx-book/project-gallery/

void chorus_t::tick(int system_sample_rate, TJBox_Float32 *samples) {
	if (system_sample_rate < 1) {
		system_sample_rate = 44100;
	}
	if (properties->chorus_enable && !chorus_enable_prev) {
		delay_line_l->clear();
		delay_line_r->clear();
	}
	if (system_sample_rate != system_sample_rate_prev) {
		set_smoother(system_sample_rate);
		system_sample_rate_prev = system_sample_rate;
	}
	chorus_enable_prev = properties->chorus_enable != 0;
	if (properties->chorus_enable) {
		if (my_fabs(samples[0]) > 2e-8 || my_fabs(samples[1]) > 2e-8) {
			silence_counter = 0;
		}
		if (silence_counter < 44100) {
			if (update_counter == 0) {
				update_counter = CHORUS_UPDATE_DIVIDER;
				update_counter--;
				capture_properties(system_sample_rate);
			}
			else {
				update_counter--;
			}
			// modulation filtering
			values_filtered = iir_old_vec*values_filtered + iir_new_vec*values;
			// effect
			if (!(lfo_x >= 0.0f)) {
				lfo_x = 0.0f;
			}
			TJBox_Float32 lfo_sample = triangle_sample(lfo_x);
			lfo_x += chorus_rate_value / (TJBox_Float32)system_sample_rate;
			if (lfo_x >= 1.0f) {
				lfo_x -= (int)lfo_x;
			}
			TJBox_Float32 base_delay_samples = values_filtered[CHORUS_DELAY_VALUE]*0.001f*system_sample_rate;
			TJBox_Float32 samples_mod = values_filtered[CHORUS_DEPTH_VALUE]*lfo_sample*base_delay_samples;
			TJBox_Float32 delay_l = base_delay_samples + samples_mod;
			if (delay_l < 0.0) {
				delay_l = 0.0;
			}
			TJBox_Float32 delay_r = base_delay_samples - samples_mod;
			if (delay_r < 0.0) {
				delay_r = 0.0;
			}
			// delayed() reads two samples past the requested time. Stay inside
			// the line instead of wrapping into the opposite end of the buffer.
			TJBox_Float32 delay_limit = (TJBox_Float32)(delay_line_l->capacity() - 4);
			if (delay_l > delay_limit) {
				delay_l = delay_limit;
			}
			if (delay_r > delay_limit) {
				delay_r = delay_limit;
			}
			TJBox_Float32 l_delayed = delay_line_l->delayed(delay_l);
			TJBox_Float32 r_delayed = delay_line_r->delayed(delay_r);
			delay_line_l->pushSample(samples[0] + 0.01f*values_filtered[CHORUS_FEEDBACK_VALUE]*l_delayed);
			delay_line_r->pushSample(samples[1] + 0.01f*values_filtered[CHORUS_FEEDBACK_VALUE]*r_delayed);
			delay_line_l->popSample();
			delay_line_r->popSample();
			TJBox_Float32 l_delayed_neg_hp = vcf_l->lp_1(system_sample_rate, 600, l_delayed);
			TJBox_Float32 r_delayed_neg_hp = vcf_r->lp_1(system_sample_rate, 600, r_delayed);
			TJBox_Float32 chorus_out_l = l_delayed + 0.6f*r_delayed_neg_hp;
			TJBox_Float32 chorus_out_r = r_delayed + 0.6f*l_delayed_neg_hp;
			//chorus_out_l /= 1.6f;
			//chorus_out_r /= 1.6f;
			samples[0] = values_filtered[CHORUS_MIX_VALUE]*chorus_out_l + (1 - values_filtered[CHORUS_MIX_VALUE])*samples[0];
			samples[1] = values_filtered[CHORUS_MIX_VALUE]*chorus_out_r + (1 - values_filtered[CHORUS_MIX_VALUE])*samples[1];
			silence_counter++;
		}
		if (my_fabs(samples[0]) > 2e-8 || my_fabs(samples[1]) > 2e-8) {
			silence_counter = 0;
		}
	}
}
