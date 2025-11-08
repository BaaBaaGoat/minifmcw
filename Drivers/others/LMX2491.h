#ifndef LMX2491_H_INCLUDED
#define LMX2491_H_INCLUDED

void send_LMX2491(unsigned char addr, unsigned int data);
unsigned int read_LMX2491(unsigned int addr);
void init_LMX2491(void);
char read_lock_status_LMX2491(char print_result);

void set_CW_frequency_LMX2491(float frequency);
void enable_CW_mode(void);
void enable_sweep_mode(void);
void setup_ramp_0(float F_start, float F_stop, float ramp_up_length_us,float ramp_down_length_us);

#endif /* LMX2491_H_INCLUDED */
