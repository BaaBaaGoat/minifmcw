#include "main.h"
#include "radar_collector.h"
#include "arm_math.h"
#include "arm_const_structs.h"
#include "fft_tables.h"
#include "string.h"
#include "stdio.h"
extern UART_HandleTypeDef huart1;
extern TIM_HandleTypeDef htim1;
volatile uint16_t debug_time[100];

float fft_in[16384];
float radar_data[8193*2];
float distcoe;// 1个fft 下标等于多少距离

float radar_value=0;
float radar_dist;
float radar_power;
float GAUSSTABLE[100];

#define HIGHPASS_COE 5

#define FILTCOE 23
#define FILTCOE2 0.1

void acquisition_init(){
	//计算FFT Bin与距离的对应关系
	float freq = ADC_FSPS /8192;
	float dFdT = (PLL_FSTOP-PLL_FSTART) / (PLL_RAMPTIME_US/1e6);
	float time = freq / dFdT;
	distcoe = time * 1.5e8;
	for(int i=0;i<100;i++)GAUSSTABLE[i]=exp(-0.1*i);
}



void acquisition(){
		if(radar_done){
			radar_done=0;
			
			
			uint32_t tick_start, tick_end, tick_elapsed;
			uint16_t cnt_start, cnt_end, cnt_elapsed;
			char msg[100];
			int len;
			
			
			tick_start = HAL_GetTick();
			cnt_start = htim1.Instance->CNT;
			
			int adcbuf_Reading=1-adcbuf_Writing;
			for(int i=0;i<8192;i++){
				fft_in[i]=adcbuf[adcbuf_Reading][256+i];
			}		
			float meanval;
			arm_mean_f32( fft_in,8192,&meanval); 
			arm_offset_f32( fft_in,-meanval,fft_in,8192);
			arm_mult_f32 (fft_in, hanning8192,fft_in, 8192);
			
			rfft8192(fft_in,radar_data);
			arm_cmplx_mag_f32 (radar_data+2,radar_data,8192);
			//%% 消除直流(来源于近距离直接耦合)
			for(int i=0;i<HIGHPASS_COE*10;i++){
				radar_data[i] = (1-exp(-(i+1)/HIGHPASS_COE))*radar_data[i];
			}
			//%% 归一化读数
			float k;
			arm_dot_prod_f32(radar_data,radar_data,8192,&k);
			arm_scale_f32(radar_data,1/sqrtf(k),radar_data,8192);
			if(!isfinite(radar_value) || radar_value>8192 || radar_value<0)radar_value=0;
			
			
			//%% 高度判决逻辑
			for(int i=0;i<8192;i++){
			   //连续性滤波
				float offset = i - radar_value;
				float mask;
				if(fabs(offset) > FILTCOE*3)mask=FILTCOE2;
				else {
					// k:0~90
					int k = (offset/FILTCOE)*(offset/FILTCOE) * 10;
					if(k<0)k=0;
					if(k>=100)k=99;
					mask=FILTCOE2 + (1-FILTCOE2)*GAUSSTABLE[k];
					
				}
			  radar_data[8192+i] = radar_data[i] * mask;
			}
			 //取滤波后的峰值
			float power;
			uint32_t index;
			arm_max_f32( radar_data+8192,8192,&radar_power,&index);
			radar_value = index;
			if(index>0 && index<8191){
				float y1=radar_data[8192+index-1];
				float y2=radar_data[8192+index];
				float y3=radar_data[8192+index+1];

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
					radar_value = radar_value + x_peak;
				}
			}
			 radar_dist = distcoe*radar_value;
			
			
			
			
			
			// FFT 后的计时
			tick_end = HAL_GetTick();
			cnt_end = htim1.Instance->CNT;

			tick_elapsed = tick_end - tick_start;
			cnt_elapsed = cnt_end - cnt_start;
			len = sprintf(msg, "Time - HAL_GetTick: %2lu ms, Timer CNT: %u  power %f dist %f\r\n", tick_elapsed, cnt_elapsed,radar_power,radar_dist);
			HAL_UART_Transmit(&huart1, (uint8_t*)msg, len, 1000);
			
			
		}
}