#include "tan.h"
#include "tanh.h"
#include "tanh4.h"

#define PI 3.14159265358979323846f
#define tanf(x) tan_lookup_fast(x)
#define tanhf(x) tanh_lookup_fast(x)
#define tanh4f(x) tanh4_lookup_fast(x)
#define fabs(x) ((x) > 0 ? (x) : -(x))

#define FILTER1_MODE_1_POLE_LOW 0
#define FILTER1_MODE_2_POLE_LOW 1
#define FILTER1_MODE_3_POLE_LOW 2
#define FILTER1_MODE_4_POLE_LOW 3
#define FILTER1_MODE_1_POLE_HIGH 4
#define FILTER1_MODE_2_POLE_HIGH 5
#define FILTER1_MODE_3_POLE_HIGH 6
#define FILTER1_MODE_4_POLE_HIGH 7
#define FILTER1_MODE_2_POLE_BAND 8
#define FILTER1_MODE_4_POLE_BAND 9
#define FILTER1_MODE_2_POLE_NOTCH 10
#define FILTER1_MODE_3_POLE_PHASE 11
#define FILTER1_MODE_2_HIGH_1_LOW 12
#define FILTER1_MODE_3_HIGH_1_LOW 13
#define FILTER1_MODE_2_NOTCH_1_LOW 14
#define FILTER1_MODE_3_PHASE_1_LOW 15

inline TJBox_Float32 tan_lookup(TJBox_Float32 x) {
	if (x < 0) {
		x = -x;
		TJBox_Float32 findex = x*TAN_TABLE_MULT;
		int floored = (int)findex;
		TJBox_Float32 frac = findex - floored; 
		TJBox_Float32 val_1 = *(TJBox_Float32*)(tan_table+floored);
		TJBox_Float32 val_2 = *(TJBox_Float32*)(tan_table+floored+1);
		return -((1 - frac)*val_1 + frac*val_2);
	}
	else {
		TJBox_Float32 findex = x*TAN_TABLE_MULT;
		int floored = (int)findex;
		TJBox_Float32 frac = findex - floored; 
		TJBox_Float32 val_1 = *(TJBox_Float32*)(tan_table+floored);
		TJBox_Float32 val_2 = *(TJBox_Float32*)(tan_table+floored+1);
		return (1 - frac)*val_1 + frac*val_2;
	}
}

inline TJBox_Float32 tan_lookup_fast(TJBox_Float32 x) {
	if (x < 0) {
		x = -x;
		TJBox_Float32 findex = x*TAN_TABLE_MULT;
		int floored = (int)findex;
		TJBox_Float32 val_1 = *(TJBox_Float32*)(tan_table+floored);
		return -val_1;
	}
	else {
		TJBox_Float32 findex = x*TAN_TABLE_MULT;
		int floored = (int)findex;
		TJBox_Float32 val_1 = *(TJBox_Float32*)(tan_table+floored);
		return val_1;
	}
}

inline TJBox_Float32 tanh_lookup(TJBox_Float32 x) {
	if (x < 0) {
		x = -x;
		TJBox_Float32 findex = x*TANH_TABLE_MULT;
		int floored = (int)findex;
		if (floored > TANH_TABLE_SIZE-2) { 
			return -1.0f;
		}
		else {
			TJBox_Float32 frac = findex - floored; 
			TJBox_Float32 val_1 = *(TJBox_Float32*)(tanh_table+floored);
			TJBox_Float32 val_2 = *(TJBox_Float32*)(tanh_table+floored+1);
			return -((1 - frac)*val_1 + frac*val_2);
		}
	}
	else {
		TJBox_Float32 findex = x*TANH_TABLE_MULT;
		int floored = (int)findex;
		if (floored > TANH_TABLE_SIZE-2) { 
			return 1.0f;
		}
		else {
			TJBox_Float32 frac = findex - floored;
			TJBox_Float32 val_1 = *(TJBox_Float32*)(tanh_table+floored);
			TJBox_Float32 val_2 = *(TJBox_Float32*)(tanh_table+floored+1);
			return (1 - frac)*val_1 + frac*val_2;
		}
	}
}

inline TJBox_Float32 tanh_lookup_fast(TJBox_Float32 x) {
	if (x < 0) {
		x = -x;
		TJBox_Float32 findex = x*TANH_TABLE_MULT;
		int floored = (int)findex;
		if (floored > TANH_TABLE_SIZE-2) { 
			return -1.0f;
		}
		else {
			TJBox_Float32 val_1 = *(TJBox_Float32*)(tanh_table+floored);
			return -val_1;
		}
	}
	else {
		TJBox_Float32 findex = x*TANH_TABLE_MULT;
		int floored = (int)findex;
		if (floored > TANH_TABLE_SIZE-2) { 
			return 1.0f;
		}
		else {
			TJBox_Float32 val_1 = *(TJBox_Float32*)(tanh_table+floored);
			return val_1;
		}
	}
}

inline TJBox_Float32 tanh4_lookup(TJBox_Float32 x) {
	if (x < 0) {
		x = -x;
		TJBox_Float32 findex = x*TANH4_TABLE_MULT;
		int floored = (int)findex;
		if (floored > TANH4_TABLE_SIZE-2) { 
			return -1.0f;
		}
		else {
			TJBox_Float32 frac = findex - floored; 
			TJBox_Float32 val_1 = *(TJBox_Float32*)(tanh4_table+floored);
			TJBox_Float32 val_2 = *(TJBox_Float32*)(tanh4_table+floored+1);
			return -((1 - frac)*val_1 + frac*val_2);
		}
	}
	else {
		TJBox_Float32 findex = x*TANH4_TABLE_MULT;
		int floored = (int)findex;
		if (floored > TANH4_TABLE_SIZE-2) { 
			return 1.0f;
		}
		else {
			TJBox_Float32 frac = findex - floored;
			TJBox_Float32 val_1 = *(TJBox_Float32*)(tanh4_table+floored);
			TJBox_Float32 val_2 = *(TJBox_Float32*)(tanh4_table+floored+1);
			return (1 - frac)*val_1 + frac*val_2;
		}
	}
}

inline TJBox_Float32 tanh4_lookup_fast(TJBox_Float32 x) {
	if (x < 0) {
		x = -x;
		TJBox_Float32 findex = x*TANH4_TABLE_MULT;
		int floored = (int)findex;
		if (floored > TANH4_TABLE_SIZE-2) { 
			return -1.0f;
		}
		else {
			TJBox_Float32 val_1 = *(TJBox_Float32*)(tanh4_table+floored);
			return -val_1;
		}
	}
	else {
		TJBox_Float32 findex = x*TANH4_TABLE_MULT;
		int floored = (int)findex;
		if (floored > TANH4_TABLE_SIZE-2) { 
			return 1.0f;
		}
		else {
			TJBox_Float32 val_1 = *(TJBox_Float32*)(tanh4_table+floored);
			return val_1;
		}
	}
}

// ~jos/filters/Direct_Form_I.html
class tf1_t {
private:
	TJBox_Float32 prevInput, prevOutput;
public:
	tf1_t(void) : prevInput(0.0), prevOutput(0.0) {
	}
	inline TJBox_Float32 tick(TJBox_Float32 b0, TJBox_Float32 b1, TJBox_Float32 a1, TJBox_Float32 input) {
		TJBox_Float32 output;
		TJBox_Float32 summer = input*b0 + prevInput*b1;
		output = summer - a1*prevOutput;
		prevInput = input;
		prevOutput = output;
		return output;
	}
};

class stilson_pole_lp_t {
private:
	tf1_t *tf1;
public:
	stilson_pole_lp_t(void) {
		tf1 = new tf1_t();
	}
	~stilson_pole_lp_t() {
		delete tf1;
	}
	inline TJBox_Float32 tick(TJBox_Float32 p, TJBox_Float32 input) {
		TJBox_Float32 b0 = 0.7692307692307692045f + 0.7692307692307692045f*p;
		TJBox_Float32 b1 = 0.23076923076923075281f + 0.23076923076923075281f*p;
		TJBox_Float32 a1 = p;
		return tf1->tick(b0, b1, a1, input);
	}
};

class pirkle_pole_lp_t {
public:
	TJBox_Float32 s_n;
public:
	pirkle_pole_lp_t(void) : s_n(0.0) {
	}
	void reset(void) {
		s_n = 0.0f;
	}
	inline TJBox_Float32 tick(TJBox_Float32 alpha, TJBox_Float32 input) {
		TJBox_Float32 sum_l = input - s_n;
		TJBox_Float32 v_n = alpha*sum_l;
		TJBox_Float32 sum_r = v_n + s_n;
		s_n = v_n + sum_r;
		return sum_r;
	}
};

class pirkle_pole_lp_simd_t {
public:
	float4x32 s_n;
public:
	pirkle_pole_lp_simd_t(void) {
		float4x32 zeros = {0.0, 0.0, 0.0, 0.0};
		s_n = zeros;
	}
	void reset(void) {
		float4x32 zeros = {0.0, 0.0, 0.0, 0.0};
		s_n = zeros;
	}
	inline float4x32 tick(float4x32 alpha, float4x32 input) {
		float4x32 sum_l = input - s_n;
		float4x32 v_n = alpha*sum_l;
		float4x32 sum_r = v_n + s_n;
		s_n = v_n + sum_r;
		return sum_r;
	}
};

class dangelo_stage_t {
private:
	TJBox_Float32 sum_lr_prev;
	TJBox_Float32 sum_ll_prev;
	TJBox_Float32 output_l_prev;
public:
	TJBox_Float32 g;
	TJBox_Float32 r1;
	TJBox_Float32 q0;
	TJBox_Float32 p0;
	TJBox_Float32 Vt;
	TJBox_Float32 p0_2_Vt_g;
	TJBox_Float32 over_2_Vt;
	TJBox_Float32 output_l;
	dangelo_stage_t(void) : sum_lr_prev(0.0), sum_ll_prev(0.0), output_l_prev(0.0) {
		g = 0.0;
		r1 = 0.0;
		q0 = 0.0;
		p0 = 0.0;
		Vt = 0.0;
		output_l = 0.0;
	}
	inline TJBox_Float32 tick(TJBox_Float32 input) {
		TJBox_Float32 sum_ul = input + sum_ll_prev;
		TJBox_Float32 sum_ur = sum_ul*p0*2*Vt*g + sum_lr_prev;
		TJBox_Float32 sum_lr = sum_ul*p0*2*Vt*g + sum_ur;
		output_l = tanhf(sum_ur/(2*Vt));
		TJBox_Float32 sum_ll = r1*input - q0*output_l;
		sum_lr_prev = sum_lr;
		sum_ll_prev = sum_ll;
		output_l_prev = output_l;
		return sum_ur;
	}
};

class vcf_t {
private:
	TJBox_Float32 comp;
	// D'Angelo Blam
	TJBox_Float32 sum_lr_prev;
	TJBox_Float32 sum_ll_prev;
	TJBox_Float32 output_l_prev;
	TJBox_Float32 sum_1_glob_prev;
	TJBox_Float32 sum_2_glob_prev;
	TJBox_Float32 sum_3_glob_prev;
	TJBox_Float32 sum_4_glob_prev;
	TJBox_Float32 output_prev;
	// D'Angelo
	TJBox_Float32 alphai;
	TJBox_Float32 gm1;
	TJBox_Float32 k0s;
	TJBox_Float32 k0g;
	TJBox_Float32 rg13;
	TJBox_Float32 rg2;
	TJBox_Float32 rg4;
	TJBox_Float32 qg0;
	TJBox_Float32 qg1;
	TJBox_Float32 qg2;
	TJBox_Float32 qg3;
	TJBox_Float32 sf1;
	TJBox_Float32 sf2;
	TJBox_Float32 sf3;
	TJBox_Float32 sf4;
	TJBox_Float32 si1;
	TJBox_Float32 si2;
	TJBox_Float32 si3;
	TJBox_Float32 si4;
	TJBox_Float32 sg1;
	TJBox_Float32 sg2;
	TJBox_Float32 sg3;
	TJBox_Float32 sg4;
	// Huovilainen
	TJBox_Float32 g;
	TJBox_Float32 y_a, y_b, y_c, y_d;
	TJBox_Float32 y_a_prev, y_b_prev, y_c_prev, y_d_prev;
	TJBox_Float32 dV_a_prev, dV_b_prev, dV_c_prev, dV_d_prev;
	TJBox_Float32 tanh_y_a, tanh_y_b, tanh_y_c, tanh_y_d;
	TJBox_Float32 up_index;
	TJBox_Float32 down_index;
	class resample_t *resampler;
	class circular_buffer_t *vcf_in_buffer;
	class circular_buffer_t *vcf_up_buffer;
	class circular_buffer_t *vcf_filt_buffer;
	class circular_buffer_t *vcf_down_buffer;
	// Stilson Values
	TJBox_Float32 p, c, k, y;
	// Pirkle Values
	TJBox_Float32 alpha, alpha_4, mult_0, mult_1, mult_2, mult_3, mult_4;
	float4x32 comp_vec, k_vec, alpha_vec, mult_0_vec, mult_1_vec, mult_2_vec, mult_3_vec, mult_4_vec;
	// Previous
	TJBox_Float32 freq_prev;
	TJBox_Float32 res_prev;
	int system_sample_rate_prev;
	int algorithm_prev;
	// Decimation
	TJBox_Float32 dec_output;
	float4x32 dec_output_simd;
	TJBox_Float32 dec_counter;
	// Poles
	stilson_pole_lp_t *s_pole_1;
	stilson_pole_lp_t *s_pole_2;
	stilson_pole_lp_t *s_pole_3;
	stilson_pole_lp_t *s_pole_4;
	pirkle_pole_lp_t *p_pole_1;
	pirkle_pole_lp_t *p_pole_2;
	pirkle_pole_lp_t *p_pole_3;
	pirkle_pole_lp_t *p_pole_4;
	pirkle_pole_lp_simd_t *p_pole_simd_1;
	pirkle_pole_lp_simd_t *p_pole_simd_2;
	pirkle_pole_lp_simd_t *p_pole_simd_3;
	pirkle_pole_lp_simd_t *p_pole_simd_4;
	dangelo_stage_t *d_stage_1;
	dangelo_stage_t *d_stage_2;
	dangelo_stage_t *d_stage_3;
	dangelo_stage_t *d_stage_4;
	/*
	// offset calibration
	TJBox_Float32 frequency;
	TJBox_Float32 peak;
	TJBox_Float32 peak_prev;
	int counter;
	TJBox_Float32 offset;
	TJBox_Float32 sa;
	*/
public:
	vcf_t(void);
	~vcf_t();
	TJBox_Float32 tick(int algorithm, int my_num, int system_sample_rate, int dec_post, TJBox_Float32 dec_amount, TJBox_Float32 freq, TJBox_Float32 res, int mode, TJBox_Float32 input);
	float4x32 tick_simd(int algorithm, int my_num, int system_sample_rate, int dec_post, TJBox_Float32 dec_amount, TJBox_Float32 freq, TJBox_Float32 res, int mode, float4x32 input);
	TJBox_Float32 stilson_tick(int algorithm, int system_sample_rate, TJBox_Float32 freq, TJBox_Float32 res, int mode, TJBox_Float32 input);
	TJBox_Float32 pirkle_tick(int algorithm, int my_num, int system_sample_rate, TJBox_Float32 freq, TJBox_Float32 res, int mode, TJBox_Float32 input);
	float4x32 pirkle_tick_simd(int algorithm, int my_num, int system_sample_rate, TJBox_Float32 freq, TJBox_Float32 res, int mode, float4x32 input);
	TJBox_Float32 dangelo_tick(int algorithm, int system_sample_rate, TJBox_Float32 freq, TJBox_Float32 res, int mode, TJBox_Float32 input);
	TJBox_Float32 dangelo_tick_blam(int algorithm, int system_sample_rate, TJBox_Float32 freq, TJBox_Float32 res, int mode, TJBox_Float32 input);
	TJBox_Float32 huovilainen_tick(int algorithm, int system_sample_rate, TJBox_Float32 freq, TJBox_Float32 res, int mode, TJBox_Float32 input);
	TJBox_Float32 lp_1(int system_sample_rate, TJBox_Float32 freq, TJBox_Float32 input);
	TJBox_Float32 hp_1(int system_sample_rate, TJBox_Float32 freq, TJBox_Float32 input);
	TJBox_Float32 decimation(TJBox_Float32 amount, TJBox_Float32 input);
	float4x32 decimation_simd(TJBox_Float32 amount, float4x32 input);
	void reset(void) {
		// lp_1, the path Zero Chorus actually runs, uses the scalar pole.
		// The previous reset only cleared the unused SIMD poles.
		p_pole_1->reset();
		p_pole_2->reset();
		p_pole_3->reset();
		p_pole_4->reset();
		p_pole_simd_1->reset();
		p_pole_simd_2->reset();
		p_pole_simd_3->reset();
		p_pole_simd_4->reset();
		freq_prev = -1;
		system_sample_rate_prev = 0;
		alpha = 0.0f;
		g = 0.0f;
	}
	TJBox_Float32 stateEnergy(void) const {
		TJBox_Float32 energy = 0.0f;
		TJBox_Float32 poles[4] = { p_pole_1->s_n, p_pole_2->s_n, p_pole_3->s_n, p_pole_4->s_n };
		for (int i = 0; i < 4; i++) {
			energy += poles[i] < 0.0f ? -poles[i] : poles[i];
		}
		return energy;
	}
};