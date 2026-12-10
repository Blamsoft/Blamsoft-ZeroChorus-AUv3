#include <math.h>
#include <string.h>
#include "JukeboxTypes.h"
#include "circular.h"
#include "resample.h"
#include "simd.h"
#include "vcf.h"

vcf_t::vcf_t(void) : system_sample_rate_prev(0), freq_prev(-1), res_prev(-1), algorithm_prev(-1),
	p(0.0), c(0.0), k(0.0), y(0.0), 
	alpha(0.0), alpha_4(0.0), mult_0(0.0), mult_1(0.0), mult_2(0.0), mult_3(0.0), mult_4(0.0),
	g(0), y_a(0), y_b(0), y_c(0), y_d(0), tanh_y_a(0), tanh_y_b(0), tanh_y_c(0), tanh_y_d(0),
	y_a_prev(0), y_b_prev(0), y_c_prev(0), y_d_prev(0), dV_a_prev(0), dV_b_prev(0), dV_c_prev(0), dV_d_prev(0) {
	vcf_in_buffer = new circular_buffer_t(false);
	vcf_up_buffer = new circular_buffer_t(false);
	vcf_filt_buffer = new circular_buffer_t(false);
	vcf_down_buffer = new circular_buffer_t(false);
	resampler = new resample_t();
	up_index = 0.0;
	down_index = 0.0;
	s_pole_1 = new stilson_pole_lp_t();
	s_pole_2 = new stilson_pole_lp_t();
	s_pole_3 = new stilson_pole_lp_t();
	s_pole_4 = new stilson_pole_lp_t();
	p_pole_1 = new pirkle_pole_lp_t();
	p_pole_2 = new pirkle_pole_lp_t();
	p_pole_3 = new pirkle_pole_lp_t();
	p_pole_4 = new pirkle_pole_lp_t();
	p_pole_simd_1 = new pirkle_pole_lp_simd_t();
	p_pole_simd_2 = new pirkle_pole_lp_simd_t();
	p_pole_simd_3 = new pirkle_pole_lp_simd_t();
	p_pole_simd_4 = new pirkle_pole_lp_simd_t();
	comp = 0.25f;
	float4x32 quarters = {0.25f, 0.25f, 0.25f, 0.25f};
	comp_vec = quarters;
	// D'Angelo
	alphai = 0.0;
	gm1 = 0.0;
	k0s = 0.0;
	k0g = 0.0;
	rg13 = 0.0;
	rg2 = 0.0;
	rg4 = 0.0;
	qg0 = 0.0;
	qg1 = 0.0;
	qg2 = 0.0;
	qg3 = 0.0;
	sf1 = 0.0;
	sf2 = 0.0;
	sf3 = 0.0;
	sf4 = 0.0;
	si1 = 0.0;
	si2 = 0.0;
	si3 = 0.0;
	si4 = 0.0;
	sg1 = 0.0;
	sg2 = 0.0;
	sg3 = 0.0;
	sg4 = 0.0;
	// D'Angelo Blam
	sum_lr_prev = 0.0;
	sum_ll_prev = 0.0;
	output_l_prev = 0.0;
	sum_1_glob_prev = 0.0;
	sum_2_glob_prev = 0.0;
	sum_3_glob_prev = 0.0;
	sum_4_glob_prev = 0.0;
	output_prev = 0;
	d_stage_1 = new dangelo_stage_t;
	d_stage_2 = new dangelo_stage_t;
	d_stage_3 = new dangelo_stage_t;
	d_stage_4 = new dangelo_stage_t;
	// Decimation
	dec_counter = 0.0;
	dec_output = 0.0;
	float4x32 zeros = {0.0, 0.0, 0.0, 0.0};
	dec_output_simd = zeros;
	/*
	// offset calibration
	frequency = 39;
	sa = 0.1;
	offset = 0.1;
	counter = 0;
	peak = 0.0;
	peak_prev = 0.0;
	*/
}

vcf_t::~vcf_t() {
	delete vcf_in_buffer;
	delete vcf_up_buffer;
	delete vcf_filt_buffer;
	delete vcf_down_buffer;
	delete resampler;
	delete s_pole_1;
	delete s_pole_2;
	delete s_pole_3;
	delete s_pole_4;
	delete p_pole_1;
	delete p_pole_2;
	delete p_pole_3;
	delete p_pole_4;
	delete p_pole_simd_1;
	delete p_pole_simd_2;
	delete p_pole_simd_3;
	delete p_pole_simd_4;
	delete d_stage_1;
	delete d_stage_2;
	delete d_stage_3;
	delete d_stage_4;
}

TJBox_Float32 vcf_t::tick(int algorithm, int my_num, int system_sample_rate, int dec_post, TJBox_Float32 dec_amount, TJBox_Float32 freq, TJBox_Float32 res, int mode, TJBox_Float32 input) {
	TJBox_Float32 output = 0.0;
	if (my_num == 1) {
		if (dec_post) {
			output = decimation(dec_amount, pirkle_tick(algorithm, my_num, system_sample_rate, freq, res, mode, input));
		}
		else {
			output = pirkle_tick(algorithm, my_num, system_sample_rate, freq, res, mode, decimation(dec_amount, input));
		}
	}
	else {
		output = pirkle_tick(algorithm, my_num, system_sample_rate, freq, res, mode, input);
	}
	algorithm_prev = algorithm;
	system_sample_rate_prev = system_sample_rate;
	freq_prev = freq;
	res_prev = res;
	return output;
}

float4x32 vcf_t::tick_simd(int algorithm, int my_num, int system_sample_rate, int dec_post, TJBox_Float32 dec_amount, TJBox_Float32 freq, TJBox_Float32 res, int mode, float4x32 input) {
	float4x32 output;
	if (my_num == 1) {
		if (dec_post) {
			output = decimation_simd(dec_amount, pirkle_tick_simd(algorithm, my_num, system_sample_rate, freq, res, mode, input));
		}
		else {
			output = pirkle_tick_simd(algorithm, my_num, system_sample_rate, freq, res, mode, decimation_simd(dec_amount, input));
		}
	}
	else {
		output = pirkle_tick_simd(algorithm, my_num, system_sample_rate, freq, res, mode, input);
	}
	algorithm_prev = algorithm;
	system_sample_rate_prev = system_sample_rate;
	freq_prev = freq;
	res_prev = res;
	return output;
}

inline TJBox_Float32 vcf_t::decimation(TJBox_Float32 amount, TJBox_Float32 input) {
	//return input;
	if (amount == 0.0) {
		dec_output = input;
	}
	else {
		if (dec_counter >= 1.0f) {
			dec_counter -= 1.0f;
			dec_output = input;
		}
		dec_counter += 1.0f/(1.0f + amount*50);
	}
	return dec_output;
}

inline float4x32 vcf_t::decimation_simd(TJBox_Float32 amount, float4x32 input) {
	//return input;
	if (amount == 0.0) {
		dec_output_simd = input;
	}
	else {
		if (dec_counter >= 1.0f) {
			dec_counter -= 1.0f;
			dec_output_simd = input;
		}
		dec_counter += 1.0f/(1.0f + amount*50);
	}
	return dec_output_simd;
}

TJBox_Float32 vcf_t::dangelo_tick_blam(int algorithm, int system_sample_rate, TJBox_Float32 freq, TJBox_Float32 res, int mode, TJBox_Float32 input) {
	if (algorithm) {
	}
	int oversample_factor = 4;
	TJBox_Float32 Vt = 3.5f;

	k = 4.005f*res/10;
	//TJBox_Float32 alpha_k = sqrtf(1 + sqrtf(k) - 2*sqrtf(sqrtf(k))*cosf(PI/4));
	//TJBox_Float32 fc_hat = freq/alpha_k;
	//g = fc_hat*tanf(PI*freq/(oversample_factor*system_sample_rate))/freq;
	g = tanf(PI*freq/(oversample_factor*system_sample_rate));
	TJBox_Float32 r1 = -g;
	TJBox_Float32 q0 = 1.0f - g;
	TJBox_Float32 p0 = 1.0f/(1.0f + g);

	// Stage Paramaters
	d_stage_1->g = g;
	d_stage_1->r1 = r1;
	d_stage_1->q0 = q0;
	d_stage_1->p0 = p0;
	d_stage_1->Vt = Vt;

	d_stage_2->g = g;
	d_stage_2->r1 = r1;
	d_stage_2->q0 = q0;
	d_stage_2->p0 = p0;
	d_stage_2->Vt = Vt;

	d_stage_3->g = g;
	d_stage_3->r1 = r1;
	d_stage_3->q0 = q0;
	d_stage_3->p0 = p0;
	d_stage_3->Vt = Vt;

	d_stage_4->g = g;
	d_stage_4->r1 = r1;
	d_stage_4->q0 = q0;
	d_stage_4->p0 = p0;
	d_stage_4->Vt = Vt;
	
	// Global Paramaters
	TJBox_Float32 g_over_g_plus_one_1 = g/(g + 1);
	TJBox_Float32 g_over_g_plus_one_2 = g_over_g_plus_one_1*g_over_g_plus_one_1;
	TJBox_Float32 g_over_g_plus_one_3 = g_over_g_plus_one_2*g_over_g_plus_one_1;
	TJBox_Float32 g_over_g_plus_one_4 = g_over_g_plus_one_3*g_over_g_plus_one_1;
	TJBox_Float32 p0_glob = 1/(1 + k*g_over_g_plus_one_4);
	TJBox_Float32 r1_glob = -k*4*g_over_g_plus_one_4;
	TJBox_Float32 r2_glob = -k*6*g_over_g_plus_one_4;
	TJBox_Float32 r3_glob = -k*4*g_over_g_plus_one_4;
	TJBox_Float32 r4_glob = -k*1*g_over_g_plus_one_4;
	TJBox_Float32 g_minus_1_over_g_plus_one_1 = (g - 1)/(g + 1);
	TJBox_Float32 g_minus_1_over_g_plus_one_2 = g_minus_1_over_g_plus_one_1*g_minus_1_over_g_plus_one_1;
	TJBox_Float32 g_minus_1_over_g_plus_one_3 = g_minus_1_over_g_plus_one_2*g_minus_1_over_g_plus_one_1;
	TJBox_Float32 g_minus_1_over_g_plus_one_4 = g_minus_1_over_g_plus_one_3*g_minus_1_over_g_plus_one_1;
	TJBox_Float32 q0_glob = -4*(k*g_over_g_plus_one_4 + g_minus_1_over_g_plus_one_1);
	TJBox_Float32 q1_glob = -6*(k*g_over_g_plus_one_4 + g_minus_1_over_g_plus_one_2);
	TJBox_Float32 q2_glob = -4*(k*g_over_g_plus_one_4 + g_minus_1_over_g_plus_one_3);
	TJBox_Float32 q3_glob = -1*(k*g_over_g_plus_one_4 + g_minus_1_over_g_plus_one_4);

	// upsample
	int up_size = oversample_factor;
	while (vcf_in_buffer->offset() < 4) {
		vcf_in_buffer->pushSample(input);
	}
	if (oversample_factor == 1) {
		vcf_up_buffer->pushSample(vcf_in_buffer->readSample(0));
	}
	else if (oversample_factor == 2) {
		const TJBox_Float32 delta_1 = 1.25f;
		vcf_up_buffer->pushSample(-(delta_1-1)*(delta_1-2)*(delta_1-3)*(1/6.0f)*vcf_in_buffer->readSample(0) + delta_1*(delta_1-2)*(delta_1-3)*(1/2.0f)*vcf_in_buffer->readSample(1) - delta_1*(delta_1-1)*(delta_1-3)*(1/2.0f)*vcf_in_buffer->readSample(2) + delta_1*(delta_1-1)*(delta_1-2)*(1/6.0f)*vcf_in_buffer->readSample(3));
		const TJBox_Float32 delta_2 = 1.75f;
		vcf_up_buffer->pushSample(-(delta_2-1)*(delta_2-2)*(delta_2-3)*(1/6.0f)*vcf_in_buffer->readSample(0) + delta_2*(delta_2-2)*(delta_2-3)*(1/2.0f)*vcf_in_buffer->readSample(1) - delta_2*(delta_2-1)*(delta_2-3)*(1/2.0f)*vcf_in_buffer->readSample(2) + delta_2*(delta_2-1)*(delta_2-2)*(1/6.0f)*vcf_in_buffer->readSample(3));
	}
	else {
		const TJBox_Float32 delta_1 = 1.125f;
		vcf_up_buffer->pushSample(-(delta_1-1)*(delta_1-2)*(delta_1-3)*(1/6.0f)*vcf_in_buffer->readSample(0) + delta_1*(delta_1-2)*(delta_1-3)*(1/2.0f)*vcf_in_buffer->readSample(1) - delta_1*(delta_1-1)*(delta_1-3)*(1/2.0f)*vcf_in_buffer->readSample(2) + delta_1*(delta_1-1)*(delta_1-2)*(1/6.0f)*vcf_in_buffer->readSample(3));
		const TJBox_Float32 delta_2 = 1.375f;
		vcf_up_buffer->pushSample(-(delta_2-1)*(delta_2-2)*(delta_2-3)*(1/6.0f)*vcf_in_buffer->readSample(0) + delta_2*(delta_2-2)*(delta_2-3)*(1/2.0f)*vcf_in_buffer->readSample(1) - delta_2*(delta_2-1)*(delta_2-3)*(1/2.0f)*vcf_in_buffer->readSample(2) + delta_2*(delta_2-1)*(delta_2-2)*(1/6.0f)*vcf_in_buffer->readSample(3));
		const TJBox_Float32 delta_3 = 1.625f;
		vcf_up_buffer->pushSample(-(delta_3-1)*(delta_3-2)*(delta_3-3)*(1/6.0f)*vcf_in_buffer->readSample(0) + delta_3*(delta_3-2)*(delta_3-3)*(1/2.0f)*vcf_in_buffer->readSample(1) - delta_3*(delta_3-1)*(delta_3-3)*(1/2.0f)*vcf_in_buffer->readSample(2) + delta_3*(delta_3-1)*(delta_3-2)*(1/6.0f)*vcf_in_buffer->readSample(3));
		const TJBox_Float32 delta_4 = 1.875f;
		vcf_up_buffer->pushSample(-(delta_4-1)*(delta_4-2)*(delta_4-3)*(1/6.0f)*vcf_in_buffer->readSample(0) + delta_4*(delta_4-2)*(delta_4-3)*(1/2.0f)*vcf_in_buffer->readSample(1) - delta_4*(delta_4-1)*(delta_4-3)*(1/2.0f)*vcf_in_buffer->readSample(2) + delta_4*(delta_4-1)*(delta_4-2)*(1/6.0f)*vcf_in_buffer->readSample(3));
	}
	vcf_in_buffer->popSample();

	for (int i = 0; i < up_size; i++) {
		TJBox_Float32 in_sample = vcf_up_buffer->popSample();
		TJBox_Float32 x = tanhf(-(in_sample + sum_1_glob_prev)*p0_glob/(2*Vt));
		TJBox_Float32 a_output = 2*Vt*x;
		TJBox_Float32 lp1 = d_stage_1->tick(x);
		TJBox_Float32 lp2 = d_stage_2->tick(d_stage_1->output_l);
		TJBox_Float32 lp3 = d_stage_3->tick(d_stage_2->output_l);
		TJBox_Float32 lp4 = d_stage_4->tick(d_stage_3->output_l);

		TJBox_Float32 sum_4_glob = r4_glob*in_sample + q3_glob*k*lp4;
		TJBox_Float32 sum_3_glob = r3_glob*in_sample + q2_glob*k*lp4 + sum_4_glob_prev;
		TJBox_Float32 sum_2_glob = r2_glob*in_sample + q1_glob*k*lp4 + sum_3_glob_prev;
		TJBox_Float32 sum_1_glob = r1_glob*in_sample + q0_glob*k*lp4 + sum_2_glob_prev;
		sum_4_glob_prev = sum_4_glob;
		sum_3_glob_prev = sum_3_glob;
		sum_2_glob_prev = sum_2_glob;
		sum_1_glob_prev = sum_1_glob;

		TJBox_Float32 output;
		switch (mode) {
			case FILTER1_MODE_1_POLE_LOW:
				output = lp1;
				break;
			case FILTER1_MODE_2_POLE_LOW:
				output = lp2;
				break;
			case FILTER1_MODE_3_POLE_LOW:
				output = lp3;
				break;
			case FILTER1_MODE_4_POLE_LOW:
				output = lp4;
				break;
			case FILTER1_MODE_1_POLE_HIGH:
				output = a_output - lp1;
				break;
			case FILTER1_MODE_2_POLE_HIGH:
				output = a_output - 2*lp1 + lp2;
				break;
			case FILTER1_MODE_3_POLE_HIGH:
				output = a_output - 3*lp1 + 3*lp2 - lp3;
				break;
			case FILTER1_MODE_4_POLE_HIGH:
				output = a_output - 4*lp1 + 6*lp2 - 4*lp3 + lp4;
				break;
			case FILTER1_MODE_2_POLE_BAND:
				output = 2*lp1 - 2*lp2;
				break;
			case FILTER1_MODE_4_POLE_BAND:
				output = 4*lp2 - 8*lp3 + 4*lp4;
				break;
			case FILTER1_MODE_2_POLE_NOTCH:
				output = a_output - 2*lp1 + 2*lp2;
				break;
			case FILTER1_MODE_3_POLE_PHASE:
				output = a_output - 3*lp1 + 6*lp2 - 4*lp3;
				break;
			case FILTER1_MODE_2_HIGH_1_LOW:
				output = (lp1 - 2*lp2 + lp3)/0.384900179457943f;
				break;
			case FILTER1_MODE_3_HIGH_1_LOW:
				output = (lp1 - 3*lp2 + 3*lp3 - lp4)/0.3247595264189695f;
				break;
			case FILTER1_MODE_2_NOTCH_1_LOW:
				output = lp1 - 2*lp2 + 2*lp3;
				break;
			case FILTER1_MODE_3_PHASE_1_LOW:
				output = (lp1 - 3*lp2 + 6*lp3 - 4*lp4)/0.880086296522053f;
				break;
			default:
				output = 0.0;
		}
		/* Output */
		vcf_filt_buffer->pushSample(output);
	}
	// downsample
	TJBox_Float32 output;
	if (oversample_factor > 1) {
		int down_size = resampler->ccrma(system_sample_rate, vcf_filt_buffer, vcf_down_buffer, (TJBox_Float32)up_size, 1.0f, 1.0f/oversample_factor, true, &down_index);
		if (down_size != 1) {
			//WriteDebug("Down Size: %d\n", down_size);
		}
		output = vcf_down_buffer->popSample();
	}
	else {
		output = vcf_filt_buffer->popSample();
	}
	return -(1 + comp*k)*output;
}

TJBox_Float32 vcf_t::lp_1(int system_sample_rate, TJBox_Float32 freq, TJBox_Float32 input) {
	if (freq != freq_prev || system_sample_rate != system_sample_rate_prev) {
		TJBox_Float32 omega_d = 2*PI*freq;
		TJBox_Float32 T = 1.0f/system_sample_rate;
		TJBox_Float32 omega_a = (2.0f/T)*tanf(omega_d*T/2.0f);
		g = omega_a*T/2;
		TJBox_Float32 one_over_1_plus_g = 1.0f/(1.0f + g);
		alpha = g*one_over_1_plus_g;
	}
	system_sample_rate_prev = system_sample_rate;
	freq_prev = freq;
	TJBox_Float32 lp1 = p_pole_1->tick(alpha, input);
	return lp1;
}

TJBox_Float32 vcf_t::hp_1(int system_sample_rate, TJBox_Float32 freq, TJBox_Float32 input) {
	if (freq != freq_prev || system_sample_rate != system_sample_rate_prev) {
		TJBox_Float32 omega_d = 2*PI*freq;
		TJBox_Float32 T = 1.0f/system_sample_rate;
		TJBox_Float32 omega_a = (2.0f/T)*tanf(omega_d*T/2.0f);
		g = omega_a*T/2;
		TJBox_Float32 one_over_1_plus_g = 1.0f/(1.0f + g);
		alpha = g*one_over_1_plus_g;
	}
	system_sample_rate_prev = system_sample_rate;
	freq_prev = freq;
	TJBox_Float32 lp1 = p_pole_1->tick(alpha, input);
	return input - lp1;
}

inline float4x32 vcf_t::pirkle_tick_simd(int algorithm, int my_num, int system_sample_rate, TJBox_Float32 freq, TJBox_Float32 res, int mode, float4x32 input) {
	int oversample_factor;
	oversample_factor = 1;
	TJBox_Float32 Vt = 10.0f;

	if (freq != freq_prev || algorithm != algorithm_prev || system_sample_rate != system_sample_rate_prev) {
		TJBox_Float32 omega_d = 2*PI*freq;
		TJBox_Float32 T = 1.0f/(oversample_factor*system_sample_rate);
		TJBox_Float32 omega_a = (2.0f/T)*tanf(omega_d*T/2.0f);
		g = omega_a*T/2;
		TJBox_Float32 one_over_1_plus_g = 1.0f/(1.0f + g);
		alpha = g*one_over_1_plus_g;
		TJBox_Float32 alpha_2 = alpha*alpha;
		TJBox_Float32 alpha_3 = alpha_2*alpha;
		alpha_4 = alpha_3*alpha;
		mult_4 = one_over_1_plus_g;
		mult_3 = alpha*one_over_1_plus_g;
		mult_2 = alpha_2*one_over_1_plus_g;
		mult_1 = alpha_3*one_over_1_plus_g;
		mult_0 = 1.0f/(1 + k*alpha_4);

		float4x32 alpha_vec_tmp = {alpha, alpha, 0.0, 0.0};
		float4x32 mult_4_vec_tmp = {mult_4, mult_4, 0.0, 0.0};
		float4x32 mult_3_vec_tmp = {mult_3, mult_3, 0.0, 0.0};
		float4x32 mult_2_vec_tmp = {mult_2, mult_2, 0.0, 0.0};
		float4x32 mult_1_vec_tmp = {mult_1, mult_1, 0.0, 0.0};
		float4x32 mult_0_vec_tmp = {mult_0, mult_0, 0.0, 0.0};

		alpha_vec = alpha_vec_tmp;
		mult_4_vec = mult_4_vec_tmp;
		mult_3_vec = mult_3_vec_tmp;
		mult_2_vec = mult_2_vec_tmp;
		mult_1_vec = mult_1_vec_tmp;
		mult_0_vec = mult_0_vec_tmp;
	}

	if (res != res_prev || algorithm != algorithm_prev || system_sample_rate != system_sample_rate_prev) {
		k = 4.005f*res/10;
		mult_0 = 1.0f/(1 + k*alpha_4);

		float4x32 k_vec_tmp = {k, k, 0.0, 0.0};
		float4x32 mult_0_vec_tmp = {mult_0, mult_0, 0.0, 0.0};

		k_vec = k_vec_tmp;
		mult_0_vec = mult_0_vec_tmp;
	}

	float4x32 final_output;

	float4x32 in_sample;
	float4x32 x;
	if (my_num == 1) {
		in_sample = input;
		float4x32 sum_l = mult_1_vec*p_pole_simd_1->s_n + mult_2_vec*p_pole_simd_2->s_n + mult_3_vec*p_pole_simd_3->s_n + mult_4_vec*p_pole_simd_4->s_n;
		float4x32 u_n = (in_sample - k_vec*sum_l)*mult_0_vec;
		if (k > 3.95) {
			x[0] = 2*Vt*tanhf(u_n[0]/(2*Vt));
			x[1] = 2*Vt*tanhf(u_n[1]/(2*Vt));
		}
		else {
			x = u_n;
		}
	}
	else {
		in_sample[0] = 2*Vt*tanhf(input[0]/(2*Vt));
		in_sample[1] = 2*Vt*tanhf(input[1]/(2*Vt));
		float4x32 sum_l = mult_1_vec*p_pole_simd_1->s_n + mult_2_vec*p_pole_simd_2->s_n + mult_3_vec*p_pole_simd_3->s_n + mult_4_vec*p_pole_simd_4->s_n;
		float4x32 u_n = (in_sample - k_vec*sum_l)*mult_0_vec;
		x[0] = 2*Vt*tanhf(u_n[0]/(2*Vt));
		x[1] = 2*Vt*tanhf(u_n[1]/(2*Vt));
	}
	float4x32 lp1 = p_pole_simd_1->tick(alpha_vec, x);
	float4x32 lp2 = p_pole_simd_2->tick(alpha_vec, lp1);
	float4x32 lp3 = p_pole_simd_3->tick(alpha_vec, lp2);
	float4x32 lp4 = p_pole_simd_4->tick(alpha_vec, lp3);

	switch (mode) {
		case FILTER1_MODE_1_POLE_LOW:
			final_output = lp1;
			break;
		case FILTER1_MODE_2_POLE_LOW:
			final_output = lp2;
			break;
		case FILTER1_MODE_3_POLE_LOW:
			final_output = lp3;
			break;
		case FILTER1_MODE_4_POLE_LOW:
			final_output = lp4;
			break;
		case FILTER1_MODE_1_POLE_HIGH:
			final_output = x - lp1;
			break;
		case FILTER1_MODE_2_POLE_HIGH:
			{
				float4x32 two = {2, 2, 2, 2};
				final_output = x - two*lp1 + lp2;
				break;
			}
		case FILTER1_MODE_3_POLE_HIGH:
			{
				float4x32 three = {3, 3, 3, 3};
				final_output = x - three*lp1 + three*lp2 - lp3;
				break;
			}
		case FILTER1_MODE_4_POLE_HIGH:
			{
				float4x32 four = {4, 4, 4, 4};
				float4x32 six = {6, 6, 6, 6};
				final_output = x - four*lp1 + six*lp2 - four*lp3 + lp4;
				break;
			}
		case FILTER1_MODE_2_POLE_BAND:
			{
				float4x32 two = {2, 2, 2, 2};
				final_output = two*lp1 - two*lp2;
				break;
			}
		case FILTER1_MODE_4_POLE_BAND:
			{
				float4x32 four = {4, 4, 4, 4};
				float4x32 eight = {8, 8, 8, 8};
				final_output = four*lp2 - eight*lp3 + four*lp4;
				break;
			}
		case FILTER1_MODE_2_POLE_NOTCH:
			{
				float4x32 two = {2, 2, 2, 2};
				final_output = x - two*lp1 + two*lp2;
				break;
			}
		case FILTER1_MODE_3_POLE_PHASE:
			{
				float4x32 three = {3, 3, 3, 3};
				float4x32 four = {4, 4, 4, 4};
				float4x32 six = {6, 6, 6, 6};
				final_output = x - three*lp1 + six*lp2 - four*lp3;
				break;
			}
		case FILTER1_MODE_2_HIGH_1_LOW:
			{
				float4x32 two = {2, 2, 2, 2};
				float4x32 div = {0.384900179457943f, 0.384900179457943f, 0.0, 0.0};
				final_output = (lp1 - two*lp2 + lp3)/div;
				break;
			}
		case FILTER1_MODE_3_HIGH_1_LOW:
			{
				float4x32 three = {3, 3, 3, 3};
				float4x32 div = {0.3247595264189695f, 0.3247595264189695f, 0.0, 0.0};
				final_output = (lp1 - three*lp2 + three*lp3 - lp4)/div;
				break;
			}
		case FILTER1_MODE_2_NOTCH_1_LOW:
			{
				float4x32 two = {2, 2, 2, 2};
				final_output = lp1 - two*lp2 + two*lp3;
				break;
			}
		case FILTER1_MODE_3_PHASE_1_LOW:
			{
				float4x32 three = {3, 3, 3, 3};
				float4x32 four = {4, 4, 4, 4};
				float4x32 six = {6, 6, 6, 6};
				float4x32 div = {0.880086296522053f, 0.880086296522053f, 0.0, 0.0};
				final_output = (lp1 - three*lp2 + six*lp3 - four*lp4)/div;
				break;
			}
		default:
			{
				float4x32 zeros = {0.0, 0.0, 0.0, 0.0};
				final_output = zeros;
			}
	}
	float4x32 ones = {1.0f, 1.0f, 1.0f, 1.0f};
	return (ones + comp_vec*k_vec)*final_output;
}

inline TJBox_Float32 vcf_t::pirkle_tick(int algorithm, int my_num, int system_sample_rate, TJBox_Float32 freq, TJBox_Float32 res, int mode, TJBox_Float32 input) {
	int oversample_factor;
	oversample_factor = 1;
	TJBox_Float32 Vt = 10.0f;

	if (freq != freq_prev || algorithm != algorithm_prev || system_sample_rate != system_sample_rate_prev) {
		TJBox_Float32 omega_d = 2*PI*freq;
		TJBox_Float32 T = 1.0f/(oversample_factor*system_sample_rate);
		TJBox_Float32 omega_a = (2.0f/T)*tanf(omega_d*T/2.0f);
		g = omega_a*T/2;
		TJBox_Float32 one_over_1_plus_g = 1.0f/(1.0f + g);
		alpha = g*one_over_1_plus_g;
		TJBox_Float32 alpha_2 = alpha*alpha;
		TJBox_Float32 alpha_3 = alpha_2*alpha;
		alpha_4 = alpha_3*alpha;
		mult_4 = one_over_1_plus_g;
		mult_3 = alpha*one_over_1_plus_g;
		mult_2 = alpha_2*one_over_1_plus_g;
		mult_1 = alpha_3*one_over_1_plus_g;
		mult_0 = 1.0f/(1 + k*alpha_4);
	}

	if (res != res_prev || algorithm != algorithm_prev || system_sample_rate != system_sample_rate_prev) {
		k = 4.005f*res/10;
		mult_0 = 1.0f/(1 + k*alpha_4);
	}

	TJBox_Float32 final_output;
	if (oversample_factor > 1) {
		/*
		while (vcf_in_buffer->offset() < 4) {
			vcf_in_buffer->pushSample(input);
		}
		if (oversample_factor == 2) {
			const TJBox_Float32 delta_1 = 1.25f;
			vcf_up_buffer->pushSample(-(delta_1-1)*(delta_1-2)*(delta_1-3)*(1/6.0f)*vcf_in_buffer->readSample(0) + delta_1*(delta_1-2)*(delta_1-3)*(1/2.0f)*vcf_in_buffer->readSample(1) - delta_1*(delta_1-1)*(delta_1-3)*(1/2.0f)*vcf_in_buffer->readSample(2) + delta_1*(delta_1-1)*(delta_1-2)*(1/6.0f)*vcf_in_buffer->readSample(3));
			const TJBox_Float32 delta_2 = 1.75f;
			vcf_up_buffer->pushSample(-(delta_2-1)*(delta_2-2)*(delta_2-3)*(1/6.0f)*vcf_in_buffer->readSample(0) + delta_2*(delta_2-2)*(delta_2-3)*(1/2.0f)*vcf_in_buffer->readSample(1) - delta_2*(delta_2-1)*(delta_2-3)*(1/2.0f)*vcf_in_buffer->readSample(2) + delta_2*(delta_2-1)*(delta_2-2)*(1/6.0f)*vcf_in_buffer->readSample(3));
			//vcf_up_buffer->pushSample(2*input);
			//vcf_up_buffer->pushSample(0);
		}
		else {
			const TJBox_Float32 delta_1 = 1.125f;
			vcf_up_buffer->pushSample(-(delta_1-1)*(delta_1-2)*(delta_1-3)*(1/6.0f)*vcf_in_buffer->readSample(0) + delta_1*(delta_1-2)*(delta_1-3)*(1/2.0f)*vcf_in_buffer->readSample(1) - delta_1*(delta_1-1)*(delta_1-3)*(1/2.0f)*vcf_in_buffer->readSample(2) + delta_1*(delta_1-1)*(delta_1-2)*(1/6.0f)*vcf_in_buffer->readSample(3));
			const TJBox_Float32 delta_2 = 1.375f;
			vcf_up_buffer->pushSample(-(delta_2-1)*(delta_2-2)*(delta_2-3)*(1/6.0f)*vcf_in_buffer->readSample(0) + delta_2*(delta_2-2)*(delta_2-3)*(1/2.0f)*vcf_in_buffer->readSample(1) - delta_2*(delta_2-1)*(delta_2-3)*(1/2.0f)*vcf_in_buffer->readSample(2) + delta_2*(delta_2-1)*(delta_2-2)*(1/6.0f)*vcf_in_buffer->readSample(3));
			const TJBox_Float32 delta_3 = 1.625f;
			vcf_up_buffer->pushSample(-(delta_3-1)*(delta_3-2)*(delta_3-3)*(1/6.0f)*vcf_in_buffer->readSample(0) + delta_3*(delta_3-2)*(delta_3-3)*(1/2.0f)*vcf_in_buffer->readSample(1) - delta_3*(delta_3-1)*(delta_3-3)*(1/2.0f)*vcf_in_buffer->readSample(2) + delta_3*(delta_3-1)*(delta_3-2)*(1/6.0f)*vcf_in_buffer->readSample(3));
			const TJBox_Float32 delta_4 = 1.875f;
			vcf_up_buffer->pushSample(-(delta_4-1)*(delta_4-2)*(delta_4-3)*(1/6.0f)*vcf_in_buffer->readSample(0) + delta_4*(delta_4-2)*(delta_4-3)*(1/2.0f)*vcf_in_buffer->readSample(1) - delta_4*(delta_4-1)*(delta_4-3)*(1/2.0f)*vcf_in_buffer->readSample(2) + delta_4*(delta_4-1)*(delta_4-2)*(1/6.0f)*vcf_in_buffer->readSample(3));
		}
		vcf_in_buffer->popSample();
		*/
		vcf_in_buffer->pushSample(input);
		resampler->ccrma(system_sample_rate, vcf_in_buffer, vcf_up_buffer, 1.0f, (TJBox_Float32)oversample_factor, (TJBox_Float32)oversample_factor, true, &up_index);

		for (int i = 0; i < oversample_factor; i++) {
			TJBox_Float32 in_sample;
			TJBox_Float32 x;
			if (my_num == 1) {
				in_sample = vcf_up_buffer->popSample();
				TJBox_Float32 sum_l = mult_1*p_pole_1->s_n + mult_2*p_pole_2->s_n + mult_3*p_pole_3->s_n + mult_4*p_pole_4->s_n;
				TJBox_Float32 u_n = (in_sample - k*sum_l)*mult_0;
				if (k > 3.95) {
					x = 2*Vt*tanhf(u_n/(2*Vt));
				}
				else {
					x = u_n;
				}
			}
			else {
				in_sample = 2*Vt*tanhf(vcf_up_buffer->popSample()/(2*Vt));
				TJBox_Float32 sum_l = mult_1*p_pole_1->s_n + mult_2*p_pole_2->s_n + mult_3*p_pole_3->s_n + mult_4*p_pole_4->s_n;
				TJBox_Float32 u_n = (in_sample - k*sum_l)*mult_0;
				x = 2*Vt*tanhf(u_n/(2*Vt));
			}
			TJBox_Float32 lp1 = p_pole_1->tick(alpha, x);
			TJBox_Float32 lp2 = p_pole_2->tick(alpha, lp1);
			TJBox_Float32 lp3 = p_pole_3->tick(alpha, lp2);
			TJBox_Float32 lp4 = p_pole_4->tick(alpha, lp3);
			TJBox_Float32 output;
			switch (mode) {
				case FILTER1_MODE_1_POLE_LOW:
					output = lp1;
					break;
				case FILTER1_MODE_2_POLE_LOW:
					output = lp2;
					break;
				case FILTER1_MODE_3_POLE_LOW:
					output = lp3;
					break;
				case FILTER1_MODE_4_POLE_LOW:
					output = lp4;
					break;
				case FILTER1_MODE_1_POLE_HIGH:
					output = x - lp1;
					break;
				case FILTER1_MODE_2_POLE_HIGH:
					output = x - 2*lp1 + lp2;
					break;
				case FILTER1_MODE_3_POLE_HIGH:
					output = x - 3*lp1 + 3*lp2 - lp3;
					break;
				case FILTER1_MODE_4_POLE_HIGH:
					output = x - 4*lp1 + 6*lp2 - 4*lp3 + lp4;
					break;
				case FILTER1_MODE_2_POLE_BAND:
					output = 2*lp1 - 2*lp2;
					break;
				case FILTER1_MODE_4_POLE_BAND:
					output = 4*lp2 - 8*lp3 + 4*lp4;
					break;
				case FILTER1_MODE_2_POLE_NOTCH:
					output = x - 2*lp1 + 2*lp2;
					break;
				case FILTER1_MODE_3_POLE_PHASE:
					output = x - 3*lp1 + 6*lp2 - 4*lp3;
					break;
				case FILTER1_MODE_2_HIGH_1_LOW:
					output = (lp1 - 2*lp2 + lp3)/0.384900179457943f;
					break;
				case FILTER1_MODE_3_HIGH_1_LOW:
					output = (lp1 - 3*lp2 + 3*lp3 - lp4)/0.3247595264189695f;
					break;
				case FILTER1_MODE_2_NOTCH_1_LOW:
					output = lp1 - 2*lp2 + 2*lp3;
					break;
				case FILTER1_MODE_3_PHASE_1_LOW:
					output = (lp1 - 3*lp2 + 6*lp3 - 4*lp4)/0.880086296522053f;
					break;
				default:
					output = 0.0;
			}
			vcf_filt_buffer->pushSample(output);
		}
		// downsample
		int down_size = resampler->ccrma(system_sample_rate, vcf_filt_buffer, vcf_down_buffer, (TJBox_Float32)oversample_factor, 1.0f, 1.0f/oversample_factor, true, &down_index);
		if (down_size != 1) {
			//WriteDebug("Down Size: %d\n", down_size);
		}
		final_output = vcf_down_buffer->popSample();
	}
	else {
		TJBox_Float32 in_sample;
		TJBox_Float32 x;
		if (my_num == 1) {
			in_sample = input;
			TJBox_Float32 sum_l = mult_1*p_pole_1->s_n + mult_2*p_pole_2->s_n + mult_3*p_pole_3->s_n + mult_4*p_pole_4->s_n;
			TJBox_Float32 u_n = (in_sample - k*sum_l)*mult_0;
			if (k > 3.95) {
				x = 2*Vt*tanhf(u_n/(2*Vt));
			}
			else {
				x = u_n;
			}
		}
		else {
			in_sample = 2*Vt*tanhf(input/(2*Vt));
			TJBox_Float32 sum_l = mult_1*p_pole_1->s_n + mult_2*p_pole_2->s_n + mult_3*p_pole_3->s_n + mult_4*p_pole_4->s_n;
			TJBox_Float32 u_n = (in_sample - k*sum_l)*mult_0;
			x = 2*Vt*tanhf(u_n/(2*Vt));
		}
		TJBox_Float32 lp1 = p_pole_1->tick(alpha, x);
		TJBox_Float32 lp2 = p_pole_2->tick(alpha, lp1);
		TJBox_Float32 lp3 = p_pole_3->tick(alpha, lp2);
		TJBox_Float32 lp4 = p_pole_4->tick(alpha, lp3);
		switch (mode) {
			case FILTER1_MODE_1_POLE_LOW:
				final_output = lp1;
				break;
			case FILTER1_MODE_2_POLE_LOW:
				final_output = lp2;
				break;
			case FILTER1_MODE_3_POLE_LOW:
				final_output = lp3;
				break;
			case FILTER1_MODE_4_POLE_LOW:
				final_output = lp4;
				break;
			case FILTER1_MODE_1_POLE_HIGH:
				final_output = x - lp1;
				break;
			case FILTER1_MODE_2_POLE_HIGH:
				final_output = x - 2*lp1 + lp2;
				break;
			case FILTER1_MODE_3_POLE_HIGH:
				final_output = x - 3*lp1 + 3*lp2 - lp3;
				break;
			case FILTER1_MODE_4_POLE_HIGH:
				final_output = x - 4*lp1 + 6*lp2 - 4*lp3 + lp4;
				break;
			case FILTER1_MODE_2_POLE_BAND:
				final_output = 2*lp1 - 2*lp2;
				break;
			case FILTER1_MODE_4_POLE_BAND:
				final_output = 4*lp2 - 8*lp3 + 4*lp4;
				break;
			case FILTER1_MODE_2_POLE_NOTCH:
				final_output = x - 2*lp1 + 2*lp2;
				break;
			case FILTER1_MODE_3_POLE_PHASE:
				final_output = x - 3*lp1 + 6*lp2 - 4*lp3;
				break;
			case FILTER1_MODE_2_HIGH_1_LOW:
				final_output = (lp1 - 2*lp2 + lp3)/0.384900179457943f;
				break;
			case FILTER1_MODE_3_HIGH_1_LOW:
				final_output = (lp1 - 3*lp2 + 3*lp3 - lp4)/0.3247595264189695f;
				break;
			case FILTER1_MODE_2_NOTCH_1_LOW:
				final_output = lp1 - 2*lp2 + 2*lp3;
				break;
			case FILTER1_MODE_3_PHASE_1_LOW:
				final_output = (lp1 - 3*lp2 + 6*lp3 - 4*lp4)/0.880086296522053f;
				break;
			default:
				final_output = 0.0;
		}
	}
	return (1 + comp*k)*final_output;
}

#define SQRT2	1.41421356237310f
#define VT	2.0f
#define VT2	(VT + VT)
#define VT2i	(1.0f / VT2)

TJBox_Float32 vcf_t::dangelo_tick(int algorithm, int system_sample_rate, TJBox_Float32 freq, TJBox_Float32 res, int mode, TJBox_Float32 input) {
	int oversample_factor = 4;
	
	if (res != res_prev || algorithm != algorithm_prev || system_sample_rate != system_sample_rate_prev) {
		k = 4.005f*res/10;
		float f2	= sqrtf(k);
		float f		= sqrtf(f2);
		alphai	= 1.0f / sqrtf(1.0f + f2 - SQRT2 * f);
	}
	if (freq != freq_prev || algorithm != algorithm_prev || system_sample_rate != system_sample_rate_prev) {
		g				= alphai * tanf((PI/(oversample_factor*system_sample_rate))*freq);
		float g1i		= 1.0f / (g + 1.0f);
		float g_g1		= g1i * g;
		k0s				= VT2 * g_g1;
		gm1				= g - 1.0f;
		float g_g1p2	= g_g1   * g_g1;
		float g_g1p4	= g_g1p2 * g_g1p2;
		float kg_g1p4	= k * g_g1p4;
		k0g				= (-VT2i) / (1.0f + kg_g1p4);
		float gm1_g1	= gm1 * g1i;
		float gm1_g1p2	= gm1_g1 * gm1_g1;
		float gm1_g1p3	= gm1_g1 * gm1_g1p2;
		float gm1_g1p4	= gm1_g1 * gm1_g1p3;
		rg13			= -4.0f * kg_g1p4;
		rg2				= -6.0f * kg_g1p4;
		rg4				= -kg_g1p4;
		qg0				= k * (rg13 - 4.0f * gm1_g1);
		qg1				= k * (rg2  - 6.0f * gm1_g1p2);
		qg2				= k * (rg13 - 4.0f * gm1_g1p3);
		qg3				= k * (rg4  - gm1_g1p4);
	}

    // upsample
	int up_size = oversample_factor;
	while (vcf_in_buffer->offset() < 4) {
		vcf_in_buffer->pushSample(input);
	}
	if (oversample_factor == 1) {
		vcf_up_buffer->pushSample(vcf_in_buffer->readSample(0));
	}
	else if (oversample_factor == 2) {
		const TJBox_Float32 delta_1 = 1.25f;
		vcf_up_buffer->pushSample(-(delta_1-1)*(delta_1-2)*(delta_1-3)*(1/6.0f)*vcf_in_buffer->readSample(0) + delta_1*(delta_1-2)*(delta_1-3)*(1/2.0f)*vcf_in_buffer->readSample(1) - delta_1*(delta_1-1)*(delta_1-3)*(1/2.0f)*vcf_in_buffer->readSample(2) + delta_1*(delta_1-1)*(delta_1-2)*(1/6.0f)*vcf_in_buffer->readSample(3));
		const TJBox_Float32 delta_2 = 1.75f;
		vcf_up_buffer->pushSample(-(delta_2-1)*(delta_2-2)*(delta_2-3)*(1/6.0f)*vcf_in_buffer->readSample(0) + delta_2*(delta_2-2)*(delta_2-3)*(1/2.0f)*vcf_in_buffer->readSample(1) - delta_2*(delta_2-1)*(delta_2-3)*(1/2.0f)*vcf_in_buffer->readSample(2) + delta_2*(delta_2-1)*(delta_2-2)*(1/6.0f)*vcf_in_buffer->readSample(3));
	}
	else {
		const TJBox_Float32 delta_1 = 1.125f;
		vcf_up_buffer->pushSample(-(delta_1-1)*(delta_1-2)*(delta_1-3)*(1/6.0f)*vcf_in_buffer->readSample(0) + delta_1*(delta_1-2)*(delta_1-3)*(1/2.0f)*vcf_in_buffer->readSample(1) - delta_1*(delta_1-1)*(delta_1-3)*(1/2.0f)*vcf_in_buffer->readSample(2) + delta_1*(delta_1-1)*(delta_1-2)*(1/6.0f)*vcf_in_buffer->readSample(3));
		const TJBox_Float32 delta_2 = 1.375f;
		vcf_up_buffer->pushSample(-(delta_2-1)*(delta_2-2)*(delta_2-3)*(1/6.0f)*vcf_in_buffer->readSample(0) + delta_2*(delta_2-2)*(delta_2-3)*(1/2.0f)*vcf_in_buffer->readSample(1) - delta_2*(delta_2-1)*(delta_2-3)*(1/2.0f)*vcf_in_buffer->readSample(2) + delta_2*(delta_2-1)*(delta_2-2)*(1/6.0f)*vcf_in_buffer->readSample(3));
		const TJBox_Float32 delta_3 = 1.625f;
		vcf_up_buffer->pushSample(-(delta_3-1)*(delta_3-2)*(delta_3-3)*(1/6.0f)*vcf_in_buffer->readSample(0) + delta_3*(delta_3-2)*(delta_3-3)*(1/2.0f)*vcf_in_buffer->readSample(1) - delta_3*(delta_3-1)*(delta_3-3)*(1/2.0f)*vcf_in_buffer->readSample(2) + delta_3*(delta_3-1)*(delta_3-2)*(1/6.0f)*vcf_in_buffer->readSample(3));
		const TJBox_Float32 delta_4 = 1.875f;
		vcf_up_buffer->pushSample(-(delta_4-1)*(delta_4-2)*(delta_4-3)*(1/6.0f)*vcf_in_buffer->readSample(0) + delta_4*(delta_4-2)*(delta_4-3)*(1/2.0f)*vcf_in_buffer->readSample(1) - delta_4*(delta_4-1)*(delta_4-3)*(1/2.0f)*vcf_in_buffer->readSample(2) + delta_4*(delta_4-1)*(delta_4-2)*(1/6.0f)*vcf_in_buffer->readSample(3));
	}
	vcf_in_buffer->popSample();

	for (int i = 0; i < up_size; i++) {
		TJBox_Float32 x = vcf_up_buffer->popSample();
		// Stage 1
		float yi	= tanhf(k0g * (x + sg1));
		float mix_sample = VT2*yi;
		float yd	= k0s * (yi + sf1);
		float lp1	= yd + si1;
		float yt	= tanhf(VT2i * lp1);
		si1	= yd + lp1;
		sf1	= gm1 * yt - g * yi;

		// Stage 2
		yi			= yt;
		yd			= k0s * (yi + sf2);
		float lp2	= yd + si2;
		yt			= tanhf(VT2i * lp2);
		si2			= yd + lp2;
		sf2			= gm1 * yt - g * yi;

		// Stage 3
		yi			= yt;
		yd			= k0s * (yi + sf3);
		float lp3	= yd + si3;
		yt			= tanhf(VT2i * lp3);
		si3			= yd + lp3;
		sf3			= gm1 * yt - g * yi;

		// Stage 4
		yi			= yt;
		yd			= k0s * (yi + sf4);
		float lp4	= yd + si4;
		yt			= tanhf(VT2i * lp4);
		si4			= yd + lp4;
		sf4			= gm1 * yt - g * yi;

		/* Update global states */
		sg1	= rg13 * x + qg0 * lp4 + sg2;
		sg2	= rg2  * x + qg1 * lp4 + sg3;
		sg3	= rg13 * x + qg2 * lp4 + sg4;
		sg4	= rg4  * x + qg3 * lp4;

		TJBox_Float32 output;
		switch (mode) {
			case FILTER1_MODE_1_POLE_LOW:
				output = lp1;
				break;
			case FILTER1_MODE_2_POLE_LOW:
				output = lp2;
				break;
			case FILTER1_MODE_3_POLE_LOW:
				output = lp3;
				break;
			case FILTER1_MODE_4_POLE_LOW:
				output = lp4;
				break;
			case FILTER1_MODE_1_POLE_HIGH:
				output = mix_sample - lp1;
				break;
			case FILTER1_MODE_2_POLE_HIGH:
				output = mix_sample - 2*lp1 + lp2;
				break;
			case FILTER1_MODE_3_POLE_HIGH:
				output = mix_sample - 3*lp1 + 3*lp2 - lp3;
				break;
			case FILTER1_MODE_4_POLE_HIGH:
				output = mix_sample - 4*lp1 + 6*lp2 - 4*lp3 + lp4;
				break;
			case FILTER1_MODE_2_POLE_BAND:
				output = 2*lp1 - 2*lp2;
				break;
			case FILTER1_MODE_4_POLE_BAND:
				output = 4*lp2 - 8*lp3 + 4*lp4;
				break;
			case FILTER1_MODE_2_POLE_NOTCH:
				output = mix_sample - 2*lp1 + 2*lp2;
				break;
			case FILTER1_MODE_3_POLE_PHASE:
				output = mix_sample - 3*lp1 + 6*lp2 - 4*lp3;
				break;
			case FILTER1_MODE_2_HIGH_1_LOW:
				output = (lp1 - 2*lp2 + lp3)/0.384900179457943f;
				break;
			case FILTER1_MODE_3_HIGH_1_LOW:
				output = (lp1 - 3*lp2 + 3*lp3 - lp4)/0.3247595264189695f;
				break;
			case FILTER1_MODE_2_NOTCH_1_LOW:
				output = lp1 - 2*lp2 + 2*lp3;
				break;
			case FILTER1_MODE_3_PHASE_1_LOW:
				output = (lp1 - 3*lp2 + 6*lp3 - 4*lp4)/0.880086296522053f;
				break;
			default:
				output = 0.0;
		}
		/* Output */
		vcf_filt_buffer->pushSample(output);
	}
	// downsample
	TJBox_Float32 output;
	if (oversample_factor > 1) {
		int down_size = resampler->ccrma(system_sample_rate, vcf_filt_buffer, vcf_down_buffer, (TJBox_Float32)up_size, 1.0f, 1.0f/oversample_factor, true, &down_index);
		if (down_size != 1) {
			//WriteDebug("Down Size: %d\n", down_size);
		}
		output = vcf_down_buffer->popSample();
	}
	else {
		output = vcf_filt_buffer->popSample();
	}
	return -(1 + comp*k)*output;
}

TJBox_Float32 vcf_t::stilson_tick(int algorithm, int system_sample_rate, TJBox_Float32 freq, TJBox_Float32 res, int mode, TJBox_Float32 input) {
	TJBox_Float32 Vt = 10.0f;
	/*
	// offset calibration - comp 0, 1-pole low
	freq = frequency;
	counter++;
	if (frequency < 20000 && counter < 4*system_sample_rate) {
		peak = 0;
	}
	else if (frequency < 20000 && counter > 8*system_sample_rate) {
		counter = 0;
		if (abs(peak - peak_prev) < 1e-4) { 
			if (peak < 0.2) {
				offset += sa;
			}
			else {
				offset -= sa;
				sa /= 10;
				offset += sa;
			}
			if (sa < 0.0000001) {
				WriteDebug("freq: %f, offset: %.8f, peak: %f\n", freq, offset, peak);
				frequency *= 2;
				offset = 0.1;
				sa = 0.1;
			}
		}
		peak_prev = peak;
	}
	*/
	if (freq != freq_prev || algorithm != algorithm_prev || system_sample_rate != system_sample_rate_prev) {
		TJBox_Float32 omega = 2.0f*PI*(freq/system_sample_rate);
		TJBox_Float32 pow_omega_5 = omega*omega*omega*omega*omega;
		TJBox_Float32 pow_omega_4 = omega*omega*omega*omega;
		TJBox_Float32 pow_omega_3 = omega*omega*omega;
		TJBox_Float32 pow_omega_2 = omega*omega;
		if (omega > PI/6) {
			//omega *= 0.95f;
			p = 0.0046918f*pow_omega_5 - 0.0431154f*pow_omega_4 + 0.1666894f*pow_omega_3 - 0.4407884f*pow_omega_2 + 0.9931584f*omega - 0.9935217f;
			c = 3.6311e-04f*pow_omega_5 - 1.3316e-02f*pow_omega_4+ 7.1606e-02f*pow_omega_3 - 1.6954e-01f*pow_omega_2 + 8.7065e-02f*omega + 9.9823e-01f;
		}
		else {
			//omega *= 0.97f;
			p = 0.093608f*pow_omega_5 - 0.231335f*pow_omega_4 + 0.355746f*pow_omega_3 - 0.557338f*pow_omega_2 + 1.035123f*omega - 1.000064f;
			c = -1.169892f*pow_omega_5 + 1.666437f*pow_omega_4 - 0.811486f*pow_omega_3 + 0.037621f*pow_omega_2 + 0.066306f*omega + 0.998841f;
		}
	}
	if (res != res_prev || algorithm != algorithm_prev || system_sample_rate != system_sample_rate_prev) {
		TJBox_Float32 offset = 3.049154026736668e-14f*freq*freq*freq + 4.125722954917359e-10f*freq*freq + -1.659464209646726e-06f*freq + 2.587807519019636e-02f;
		k = (4 + offset)*res/10;
	}
	TJBox_Float32 x = 2*Vt*tanh4f(input/(2*Vt));
	x -= c*k*y;
	x = 2*Vt*tanh4f(x/(2*Vt));
	TJBox_Float32 lp1 = s_pole_1->tick(p, x);
	TJBox_Float32 lp2 = s_pole_2->tick(p, lp1);
	TJBox_Float32 lp3 = s_pole_3->tick(p, lp2);
	TJBox_Float32 lp4 = s_pole_4->tick(p, lp3);
	y = lp4;
	TJBox_Float32 output;
	switch (mode) {
		case FILTER1_MODE_1_POLE_LOW:
			output = lp1;
			break;
		case FILTER1_MODE_2_POLE_LOW:
			output = lp2;
			break;
		case FILTER1_MODE_3_POLE_LOW:
			output = lp3;
			break;
		case FILTER1_MODE_4_POLE_LOW:
			output = lp4;
			break;
		case FILTER1_MODE_1_POLE_HIGH:
			output = x - lp1;
			break;
		case FILTER1_MODE_2_POLE_HIGH:
			output = x - 2*lp1 + lp2;
			break;
		case FILTER1_MODE_3_POLE_HIGH:
			output = x - 3*lp1 + 3*lp2 - lp3;
			break;
		case FILTER1_MODE_4_POLE_HIGH:
			output = x - 4*lp1 + 6*lp2 - 4*lp3 + lp4;
			break;
		case FILTER1_MODE_2_POLE_BAND:
			output = 2*lp1 - 2*lp2;
			break;
		case FILTER1_MODE_4_POLE_BAND:
			output = 4*lp2 - 8*lp3 + 4*lp4;
			break;
		case FILTER1_MODE_2_POLE_NOTCH:
			output = x - 2*lp1 + 2*lp2;
			break;
		case FILTER1_MODE_3_POLE_PHASE:
			output = x - 3*lp1 + 6*lp2 - 4*lp3;
			break;
		case FILTER1_MODE_2_HIGH_1_LOW:
			output = (lp1 - 2*lp2 + lp3)/0.384900179457943f;
			break;
		case FILTER1_MODE_3_HIGH_1_LOW:
			output = (lp1 - 3*lp2 + 3*lp3 - lp4)/0.3247595264189695f;
			break;
		case FILTER1_MODE_2_NOTCH_1_LOW:
			output = lp1 - 2*lp2 + 2*lp3;
			break;
		case FILTER1_MODE_3_PHASE_1_LOW:
			output = (lp1 - 3*lp2 + 6*lp3 - 4*lp4)/0.880086296522053f;
			break;
		default:
			output = 0.0;
	}
	/*
	// offset calibration
	if (output > peak) {
		peak = output;
	}
	*/
	return (1 + comp*k)*output;
}

inline TJBox_Float32 vcf_t::huovilainen_tick(int algorithm, int system_sample_rate, TJBox_Float32 freq, TJBox_Float32 res, int mode, TJBox_Float32 input) {
	const TJBox_Float32 Vt = 3.5f;
	
	int oversample_factor;
	if (system_sample_rate <= 48000) {
		oversample_factor = 4;
	}
	else if (system_sample_rate <= 96000) {
		oversample_factor = 2;
	
	}
	else {
		oversample_factor = 1;
	}
	/*
	// offset calibration - comp 0, 1-pole low
	freq = frequency;
	counter++;
	if (frequency < 20000 && counter < 4*system_sample_rate) {
		peak = 0;
	}
	else if (frequency < 20000 && counter > 8*system_sample_rate) {
		counter = 0;
		if (abs(peak - peak_prev) < 1e-4) { 
			if (peak < 0.2) {
				offset += sa;
			}
			else {
				offset -= sa;
				sa /= 10;
				offset += sa;
			}
			if (sa < 0.0000001) {
				WriteDebug("freq: %f, offset: %.8f, peak: %f\n", freq, offset, peak);
				frequency *= 2;
				offset = 0.1;
				sa = 0.1;
			}
		}
		peak_prev = peak;
	}
	*/
	if (res != res_prev || algorithm != algorithm_prev || system_sample_rate != system_sample_rate_prev) {
		TJBox_Float32 offset = -9.864487965661589e-14f*freq*freq*freq + -4.331215431275813e-09f*freq*freq + 1.416056440273631e-04f*freq + 1.597792238131866e-02f;
		k = (4.0f + offset)*res/10;
	}
	//vcf_in_buffer->pushSample(input);
	//int up_size = resampler->pirp(vcf_in_buffer, vcf_up_buffer, 1, oversample_factor, 2, oversample_factor, up, true, &up_index);
	//WriteDebug("up_size: %d\n", up_size);
	// upsample
	int up_size = oversample_factor;
	while (vcf_in_buffer->offset() < 4) {
		vcf_in_buffer->pushSample(input);
	}
	if (oversample_factor == 1) {
		vcf_up_buffer->pushSample(vcf_in_buffer->readSample(0));
	}
	else if (oversample_factor == 2) {
		const TJBox_Float32 delta_1 = 1.25f;
		vcf_up_buffer->pushSample(-(delta_1-1)*(delta_1-2)*(delta_1-3)*(1/6.0f)*vcf_in_buffer->readSample(0) + delta_1*(delta_1-2)*(delta_1-3)*(1/2.0f)*vcf_in_buffer->readSample(1) - delta_1*(delta_1-1)*(delta_1-3)*(1/2.0f)*vcf_in_buffer->readSample(2) + delta_1*(delta_1-1)*(delta_1-2)*(1/6.0f)*vcf_in_buffer->readSample(3));
		const TJBox_Float32 delta_2 = 1.75f;
		vcf_up_buffer->pushSample(-(delta_2-1)*(delta_2-2)*(delta_2-3)*(1/6.0f)*vcf_in_buffer->readSample(0) + delta_2*(delta_2-2)*(delta_2-3)*(1/2.0f)*vcf_in_buffer->readSample(1) - delta_2*(delta_2-1)*(delta_2-3)*(1/2.0f)*vcf_in_buffer->readSample(2) + delta_2*(delta_2-1)*(delta_2-2)*(1/6.0f)*vcf_in_buffer->readSample(3));
	}
	else {
		const TJBox_Float32 delta_1 = 1.125f;
		vcf_up_buffer->pushSample(-(delta_1-1)*(delta_1-2)*(delta_1-3)*(1/6.0f)*vcf_in_buffer->readSample(0) + delta_1*(delta_1-2)*(delta_1-3)*(1/2.0f)*vcf_in_buffer->readSample(1) - delta_1*(delta_1-1)*(delta_1-3)*(1/2.0f)*vcf_in_buffer->readSample(2) + delta_1*(delta_1-1)*(delta_1-2)*(1/6.0f)*vcf_in_buffer->readSample(3));
		const TJBox_Float32 delta_2 = 1.375f;
		vcf_up_buffer->pushSample(-(delta_2-1)*(delta_2-2)*(delta_2-3)*(1/6.0f)*vcf_in_buffer->readSample(0) + delta_2*(delta_2-2)*(delta_2-3)*(1/2.0f)*vcf_in_buffer->readSample(1) - delta_2*(delta_2-1)*(delta_2-3)*(1/2.0f)*vcf_in_buffer->readSample(2) + delta_2*(delta_2-1)*(delta_2-2)*(1/6.0f)*vcf_in_buffer->readSample(3));
		const TJBox_Float32 delta_3 = 1.625f;
		vcf_up_buffer->pushSample(-(delta_3-1)*(delta_3-2)*(delta_3-3)*(1/6.0f)*vcf_in_buffer->readSample(0) + delta_3*(delta_3-2)*(delta_3-3)*(1/2.0f)*vcf_in_buffer->readSample(1) - delta_3*(delta_3-1)*(delta_3-3)*(1/2.0f)*vcf_in_buffer->readSample(2) + delta_3*(delta_3-1)*(delta_3-2)*(1/6.0f)*vcf_in_buffer->readSample(3));
		const TJBox_Float32 delta_4 = 1.875f;
		vcf_up_buffer->pushSample(-(delta_4-1)*(delta_4-2)*(delta_4-3)*(1/6.0f)*vcf_in_buffer->readSample(0) + delta_4*(delta_4-2)*(delta_4-3)*(1/2.0f)*vcf_in_buffer->readSample(1) - delta_4*(delta_4-1)*(delta_4-3)*(1/2.0f)*vcf_in_buffer->readSample(2) + delta_4*(delta_4-1)*(delta_4-2)*(1/6.0f)*vcf_in_buffer->readSample(3));
	}
	vcf_in_buffer->popSample();
	// calculate g
	if (freq != freq_prev || algorithm != algorithm_prev || system_sample_rate != system_sample_rate_prev) {
		//WriteDebug("freq: %.8f, mult: %.8f\n", freq, 1.0 - 0.1*temp);
		//TJBox_Float32 freq_log = log10(freq);
		TJBox_Float32 mult = 1.0f; //-1.299405059576711e-02f*freq_log*freq_log*freq_log + 7.433131434957374e-02f*freq_log*freq_log + -1.300683784291986e-01f*freq_log + 1.091934356169087e+00f;
		g = 1.0f - expf(-2.0f*PI*mult*freq/(oversample_factor*system_sample_rate));
	}
	// filter
	TJBox_Float32 lp1, lp2, lp3, lp4;
	//TJBox_Float32 PI_fc_div_fs = PI*freq/(oversample_factor*system_sample_rate);
	//TJBox_Float32 A = PI_fc_div_fs*(1 - PI_fc_div_fs)/(1 + PI_fc_div_fs);
	for (int i = 0; i < up_size; i++) {
		TJBox_Float32 in = vcf_up_buffer->popSample();
		/*
		TJBox_Float32 dV_a = A*2*Vt*(-tanhf((in + k*y_d)/(2*Vt)) - tanh_y_a);
		y_a = y_a_prev + (dV_a + dV_a_prev);
		tanh_y_a = tanhf(y_a/(2*Vt));
		dV_a_prev = dV_a;
		y_a_prev = y_a;

		TJBox_Float32 dV_b = A*2*Vt*(tanh_y_a - tanh_y_b);
		y_b = y_b_prev + (dV_b + dV_b_prev);
		tanh_y_b = tanhf(y_b/(2*Vt));
		dV_b_prev = dV_b;
		y_b_prev = y_b;

		TJBox_Float32 dV_c = A*2*Vt*(tanh_y_b - tanh_y_c);
		y_c = y_c_prev + (dV_c + dV_c_prev);
		tanh_y_c = tanhf(y_c/(2*Vt));
		dV_c_prev = dV_c;
		y_c_prev = y_c;

		TJBox_Float32 dV_d = A*2*Vt*(tanh_y_c - tanh_y_d);
		y_d = y_d_prev + (dV_d + dV_d_prev);
		tanh_y_d = tanhf(y_d/(2*Vt));
		dV_d_prev = dV_d;
		y_d_prev = y_d;
		*/
		TJBox_Float32 x = in - k*0.5f*(y_d + y_d_prev);
		TJBox_Float32 tanh_x = tanhf(x/(2*Vt));
		y_a += 2*Vt*g*(tanh_x - tanh_y_a);
		tanh_y_a = tanhf(y_a/(2*Vt));
		y_b += 2*Vt*g*(tanh_y_a - tanh_y_b);
		tanh_y_b = tanhf(y_b/(2*Vt));
		y_c += 2*Vt*g*(tanh_y_b - tanh_y_c);
		tanh_y_c = tanhf(y_c/(2*Vt));
		y_d_prev = y_d;
		y_d += 2*Vt*g*(tanh_y_c - tanh_y_d);
		tanh_y_d = tanhf(y_d/(2*Vt));
		tanh_x *= (1 + comp*k);
		lp1 = (1 + comp*k)*tanh_y_a;
		lp2 = (1 + comp*k)*tanh_y_b;
		lp3 = (1 + comp*k)*tanh_y_c;
		lp4 = (1 + comp*k)*tanh_y_d;
		switch (mode) {
			case FILTER1_MODE_1_POLE_LOW:
				vcf_filt_buffer->pushSample(lp1);
				break;
			case FILTER1_MODE_2_POLE_LOW:		
				vcf_filt_buffer->pushSample(lp2);
				break;
			case FILTER1_MODE_3_POLE_LOW:
				vcf_filt_buffer->pushSample(lp3);
				break;
			case FILTER1_MODE_4_POLE_LOW:
				vcf_filt_buffer->pushSample(lp4);
				break;
			case FILTER1_MODE_1_POLE_HIGH:
				vcf_filt_buffer->pushSample(tanh_x - lp1);
				break;
			case FILTER1_MODE_2_POLE_HIGH:
				vcf_filt_buffer->pushSample(tanh_x - 2*lp1 + lp2);
				break;
			case FILTER1_MODE_3_POLE_HIGH:
				vcf_filt_buffer->pushSample(tanh_x - 3*lp1 + 3*lp2 - lp3);
				break;
			case FILTER1_MODE_4_POLE_HIGH:
				vcf_filt_buffer->pushSample(tanh_x - 4*lp1 + 6*lp2 - 4*lp3 + lp4);
				break;
			case FILTER1_MODE_2_POLE_BAND:
				vcf_filt_buffer->pushSample(2*lp1 - 2*lp2);
				break;
			case FILTER1_MODE_4_POLE_BAND:
				vcf_filt_buffer->pushSample(4*lp2 - 8*lp3 + 4*lp4);
				break;
			case FILTER1_MODE_2_POLE_NOTCH:
				vcf_filt_buffer->pushSample(tanh_x - 2*lp1 + 2*lp2);
				break;
			case FILTER1_MODE_3_POLE_PHASE:
				vcf_filt_buffer->pushSample(tanh_x - 3*lp1 + 6*lp2 - 4*lp3);
				break;
			case FILTER1_MODE_2_HIGH_1_LOW:
				vcf_filt_buffer->pushSample((lp1 - 2*lp2 + lp3)/0.384900179457943f);
				break;
			case FILTER1_MODE_3_HIGH_1_LOW:
				vcf_filt_buffer->pushSample((lp1 - 3*lp2 + 3*lp3 - lp4)/0.3247595264189695f);
				break;
			case FILTER1_MODE_2_NOTCH_1_LOW:
				vcf_filt_buffer->pushSample(lp1 - 2*lp2 + 2*lp3);
				break;
			case FILTER1_MODE_3_PHASE_1_LOW:
				vcf_filt_buffer->pushSample((lp1 - 3*lp2 + 6*lp3 - 4*lp4)/0.880086296522053f);
				break;
			default:
				vcf_filt_buffer->pushSample(0.0);
		}
	}
	// downsample
	TJBox_Float32 output ;
	if (oversample_factor > 1) {
		int down_size = resampler->ccrma(system_sample_rate, vcf_filt_buffer, vcf_down_buffer, (TJBox_Float32)up_size, 1.0f, 1.0f/oversample_factor, down, &down_index);
		if (down_size != 1) {
			//WriteDebug("Down Size: %d\n", down_size);
		}
		output = vcf_down_buffer->popSample();
	}
	else {
		output = vcf_filt_buffer->popSample();
	}
	/*
	// offset calibration
	if (output > peak) {
		peak = output;
	}
	*/
	return 2*Vt*output;
}