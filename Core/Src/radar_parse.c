#include "main.h"
#include "radar_collector.h"
#include "arm_math.h"
#include "arm_const_structs.h"
#include "fft_tables.h"
#include "string.h"
#include "stdio.h"
#include "fmcw_config.h"

#ifndef MIN
#define MIN(a,b) (((a) < (b)) ? (a) : (b))
#endif

#define HIGHPASS_COE (g_config.highpass_coe)
#define FILTCOE      (g_config.filtcoe)
#define FILTCOE2     (g_config.filtcoe2)
#define DISTCAL      (g_config.distcal)

const float COMPLEMENTARY_FILTER_TimeCoe_SEC = 0.1f;

extern UART_HandleTypeDef huart1;
extern UART_HandleTypeDef huart2;
extern TIM_HandleTypeDef htim1;
volatile uint16_t debug_time[100];
uint16_t adcbuf2[RADAR_SAMPLE_COUNT];
static float fft_in[RADAR_SAMPLE_COUNT/2];
static float radar_data[RADAR_SAMPLE_COUNT+2];
static float radar_ampl[RADAR_SAMPLE_COUNT/2];
float radar_ampl_saved[2][RADAR_SAMPLE_COUNT/2];
static float distcoe,speedcoe;
static float radar_value[2]={0,0};
static float radar_dist,radar_speed;
static float radar_power[2]={0,0};
static float radar_quality_dir[2]={0,0};
static float GAUSSTABLE[100];
float dist_filted;
uint8_t signal_quality;
uint8_t radar_result_ready;


void radar_parse_init(){
	// FFT bin to distance/speed conversion (PLL freqs from g_config)
	float bw   = (float)(g_config.pll_fstop - g_config.pll_fstart);
	float fctr = (float)(g_config.pll_fstart + g_config.pll_fstop);
	float freq = ADC_FSPS / 8192.0f;
	float dFdT = bw / (PLL_RAMPTIME_US / 1e6f);
	float time = freq / dFdT;
	distcoe  = time * 1.5e8f;
	speedcoe = 3e8f * ADC_FSPS / (fctr * RADAR_SAMPLE_COUNT);
	for(int i=0;i<100;i++)GAUSSTABLE[i]=expf(-0.1f*i);
}



float medfilt3(float x[3]){
	// 冒泡排序取第二个
	// 循环展开吃满流水线
	float a = x[0], b = x[1], c = x[2];
	if(a > b){
		float temp = a;
		a = b;
		b = temp;
	}
	if(b > c){
		float temp = b;
		b = c;
		c = temp;
	}
	if(a > b){
		float temp = a;
		a = b;
		b = temp;
	}
	return b;
}
void radar_parse(){
		if(radar_done){
			radar_done=0;
			memcpy(adcbuf2,adcbuf[1-adcbuf_Writing],RADAR_SAMPLE_COUNT*2);
			for(int direction=0;direction<2;direction++){
				for(int i=0;i<8192;i++){
					fft_in[i]=adcbuf2[i+direction*8192];
				}		
				float meanval;
				arm_mean_f32( fft_in,8192,&meanval); 
				arm_offset_f32( fft_in,-meanval,fft_in,8192);
				arm_mult_f32 (fft_in, hanning8192,fft_in, 8192);
				rfft8192(fft_in,radar_data);
				arm_cmplx_mag_f32 (radar_data+2,radar_data,8192);
				//%% 消除直流(来源于近距离直接耦合)
				for(int i=0;i<HIGHPASS_COE*5;i++){
					radar_data[i] = (1-exp(-(i+1)/HIGHPASS_COE))*radar_data[i];
				}

				//%% 归一化读数
				float k;
				arm_dot_prod_f32(radar_data,radar_data,8192,&k);//k=sum(x.^2)
				arm_scale_f32(radar_data,1/sqrtf(k),radar_ampl,8192);
				memcpy(radar_ampl_saved[direction],radar_ampl,8192*sizeof(float));

				if(!isfinite(radar_value[direction]) || radar_value[direction]>8192 || radar_value[direction]<0)radar_value[direction]=0;
				
				
				//%% 高度判决逻辑
				for(int i=0;i<8192;i++){
					 //连续性滤波
					float offset = i - radar_value[direction];
					float mask;
					if(fabs(offset) > FILTCOE*3)mask=FILTCOE2;
					else {
						// k:0~90
						int k = (offset/FILTCOE)*(offset/FILTCOE) * 10;
						if(k<0)k=0;
						if(k>=100)k=99;
						mask=FILTCOE2 + (1-FILTCOE2)*GAUSSTABLE[k];
						
					}
					radar_ampl[i] *= mask;
				}
				 //取滤波后的峰值
				uint32_t index;
				arm_max_f32(radar_ampl, 8192, &radar_power[direction], &index);
				radar_value[direction] = index;

				// 信号质量：第一峰 / 第二峰 × 10，封顶100
				{
					int hw = (int)(FILTCOE * 2.0f + 0.5f);
					float peak2 = 0.0f;
					for (int j = 0; j < 8192; j++) {
						if (j < (int)index - hw || j > (int)index + hw)
							if (radar_ampl[j] > peak2) peak2 = radar_ampl[j];
					}
					float q = (peak2 > 0.0f) ? (radar_power[direction] / peak2) * 2.5f : 100.0f;
					radar_quality_dir[direction] = (q > 100.0f) ? 100.0f : q;
				}
				if(index>0 && index<8191){
					float y1=radar_ampl[index-1];
					float y2=radar_ampl[index];
					float y3=radar_ampl[index+1];
					// 二次函数插值：y = ax^2 + bx + c，其中 x1=-1, x2=0, x3=1
					// 由三点拟合：c = y2
					//           a = (y1 + y3 - 2*y2) / 2
					//           b = (y3 - y1) / 2
					// 顶点位置：x_peak = -b / (2*a)
					float a = (y1 + y3 - 2*y2) / 2.0f;
					float b = (y3 - y1) / 2.0f;

					if(a != 0.0f){
						float x_peak = -b / (2.0f * a);
						if(x_peak<-1)x_peak=-1;
						if(x_peak>1)x_peak=1;
						radar_value[direction] = (index + x_peak);
					}
				}else radar_value[direction] = index;
			}
				
			radar_dist = distcoe*(radar_value[0]+radar_value[1])/2+DISTCAL;
			radar_speed = speedcoe*(radar_value[0]-radar_value[1])/2;
			if(radar_dist<0)radar_dist=0;
			static float radar_dist_filter[3]={0,0,0};
			static float radar_speed_filter[3]={0,0,0};
			static float signal_quality_filter[3]={0,0,0};
			memmove(radar_dist_filter,radar_dist_filter+1,2*4);
			memmove(radar_speed_filter,radar_speed_filter+1,2*4);
			memmove(signal_quality_filter,signal_quality_filter+1,2*4);
			radar_dist_filter[2]= radar_dist;
			radar_speed_filter[2]= radar_speed;
			signal_quality_filter[2] = MIN(radar_quality_dir[0], radar_quality_dir[1]);
			float dist_med=medfilt3(radar_dist_filter),speed_med=medfilt3(radar_speed_filter);
		  // 互补滤波
			float coe = 1/(COMPLEMENTARY_FILTER_TimeCoe_SEC * RADAR_FRAMERATE);
			dist_filted = dist_med *coe + (dist_filted+speed_med/RADAR_FRAMERATE)*(1-coe);
			signal_quality=medfilt3(signal_quality_filter);
			radar_result_ready=1;
		}
}