#define CHORUS_UPDATE_DIVIDER 64

class data_t {
public:
    int chorus_enable;
    TJBox_Float32 chorus_delay_value;
    TJBox_Float32 chorus_rate_value;
    TJBox_Float32 chorus_depth_filtered;
    TJBox_Float32 chorus_feedback_value;
    TJBox_Float32 chorus_mix_filtered;
    data_t() {
        chorus_enable = 1;
        // Factory defaults, matching the audio unit (delay ms, rate Hz,
        // depth and mix as fractions, feedback percent). Leaving these
        // uninitialized fed the first tick whatever was on the stack.
        chorus_delay_value = 10.0f;
        chorus_rate_value = 2.0f;
        chorus_depth_filtered = 0.10f;
        chorus_feedback_value = 0.0f;
        chorus_mix_filtered = 0.25f;
    }
};

class chorus_t {
private:
	// data
	int silence_counter;
	int update_counter;
	int system_sample_rate_prev;
	TJBox_Float32 lfo_x;
	class circular_buffer_t *delay_line_l;
	class circular_buffer_t *delay_line_r;
	class vcf_t *vcf_l;
	class vcf_t *vcf_r;
	bool chorus_enable_prev;
	float4x32 iir_new_vec;
	float4x32 iir_old_vec;
	float4x32 values;
	float4x32 values_filtered;
	TJBox_Float32 chorus_rate_value;
	// functions
	TJBox_Float32 triangle_sample(TJBox_Float32 x);
	void set_smoother(int system_sample_rate);
	void capture_properties(int system_sample_rate);
	// GUI Interface
	class data_t const *const properties;
public:
	// data
	int velocity;
	TJBox_Float32 random;
	TJBox_Float32 *note_number;
	int voice;
	// Public Interface
	chorus_t(data_t const *const properties_init);
	~chorus_t();
	void tick(int system_sample_rate, TJBox_Float32 *samples);
	// Rebuilds smoother state at the host rate and clears delay, LFO, and
	// filter memory. Does not put parameters back to the factory defaults.
	void reset(int system_sample_rate);
	float delayEnergy() const;
	float filterEnergy() const;
	float lfoPhase() const { return lfo_x; }
	int silenceCounter() const { return silence_counter; }
	int updateCounter() const { return update_counter; }
	int samplingFrequency() const { return system_sample_rate_prev; }
	float filteredMix() const;
	float smootherCoeff() const { return iir_new_vec[0]; }
	bool coefficientsFinite() const;
};

// values[] slots. filteredMix() is defined below so it can name the mix slot.
enum {
	CHORUS_DELAY_VALUE = 0,
	CHORUS_DEPTH_VALUE = 1,
	CHORUS_FEEDBACK_VALUE = 2,
	CHORUS_MIX_VALUE = 3
};

inline float chorus_t::filteredMix() const { return values_filtered[CHORUS_MIX_VALUE]; }
