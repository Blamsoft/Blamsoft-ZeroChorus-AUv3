#define SAMPLES_PER_ZERO_CROSSING 512
#define KAISER_BETA 6
#define NUMBER_OF_ZERO_CROSSINGS 5
#define MAX_ORDER 10

class circular_buffer_t;

class resample_t {
	public:
		resample_t(void);
		~resample_t();
		int ccrma(int system_sample_rate,
				  circular_buffer_t *input,  
				  circular_buffer_t *output, 
				  TJBox_Float32 in_size,
				  TJBox_Float32 out_size,
				  TJBox_Float32 rho, 
				  bool strict,
				  TJBox_Float32 *index_float);
		int pirp(circular_buffer_t *input,  
				 circular_buffer_t *output, 
				 TJBox_Float32 in_size,
				 TJBox_Float32 out_size,
				 int order,
				 TJBox_Float32 rho, 
				 bool strict,
				 TJBox_Float32 *index_TJBox_Float32);
	private:
		void create_window(int number_of_zero_crossings);
		// windowed sinc
		TJBox_Float32 *h;
};

enum resample_type {
	in,
	down,
	up,
	out,
	number_of_types,
};
