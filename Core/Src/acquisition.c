#include "main.h"
#include "radar_collector.h"
#include "arm_math.h"
#include "arm_const_structs.h"
#include "fft_tables.h"
#include "string.h"
#include "stdio.h"
#include "usbd_cdc_if.h"


#include <common/mavlink.h>
#include <common/common.h>
#include <common/mavlink_msg_distance_sensor.h>

#define HIGHPASS_COE 2.5 // 消除直流的滤波系数 实验确定值
#define FILTCOE 12       // 距离门宽度 距离门以内的 乘以以这个为标准差的高斯窗 实验确定值
#define FILTCOE2 0.1     // 距离门深度 距离门以外的乘以这个系数 实验确定值
#define DISTCAL -0.3     // 距离固定偏差校准值 实验确定值 

const float RADAR_FRAMERATE =30; // radar_done频率 
const float COMPLEMENTARY_FILTER_TimeCoe_SEC =0.1;  // 互补滤波时间常数 高度阶跃(如飞跃大楼)后响应的时间常数

// MAVLINK输出固定字段值
const float quaternion[4]={0,0,0,0};// 天线用安装角度常量而非四元数定义方向
const float fov = 30*3.14/180; // HFSS给出的天线first null beamwidth

extern UART_HandleTypeDef huart1;
extern UART_HandleTypeDef huart2;
extern TIM_HandleTypeDef htim1;
volatile uint16_t debug_time[100];

float fft_in[16384];
float radar_data[8193*2];
float radar_static[8193*2];
float radar_ampl[8192];
float radar_ampl2[8192];
float distcoe,speedcoe;// 1个fft 下标等于多少距离
float dist_filted;
float radar_value[2]={0,0};
float radar_dist,radar_speed;
float radar_power[2]={0,0};
float GAUSSTABLE[100];
char msg[MAVLINK_MAX_PACKET_LEN];
char msg2[100];

struct{
	uint32_t header[2];
	uint16_t buffer[16384];
} usb_buffer={{0x5BCEFA,0xF5A9B8},{0xFFFFFF}};

static uint16_t* adcbuf2=usb_buffer.buffer;


static int rolling = 0;


void acquisition_init(){
	//计算FFT Bin与距离的对应关系
	float freq = ADC_FSPS /8192;
	float dFdT = (PLL_FSTOP-PLL_FSTART) / (PLL_RAMPTIME_US/1e6);
	float time = freq / dFdT;
	distcoe = time * 1.5e8;
	speedcoe = 3e8 * ADC_FSPS / ((PLL_FSTART+PLL_FSTOP) * RADAR_SAMPLE_COUNT);
	for(int i=0;i<100;i++)GAUSSTABLE[i]=exp(-0.1*i);
}

//float MIN(float x,float y){
//	if(x>y)return y;else return x;
//}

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
void acquisition(){
		if(radar_done){
			radar_done=0;
			memcpy(adcbuf2,adcbuf[1-adcbuf_Writing],16384*2);
			//CDC_Transmit_FS((void*)&usb_buffer,sizeof(usb_buffer));
			rolling = rolling - rolling%2;
			
			for(int direction=0;direction<2;direction++){
				rolling++;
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
				for(int i=0;i<HIGHPASS_COE*10;i++){
					radar_data[i] = (1-exp(-(i+1)/HIGHPASS_COE))*radar_data[i];
				}

				//%% 归一化读数
				float k;
				arm_dot_prod_f32(radar_data,radar_data,8192,&k);//k=sum(x.^2)
				arm_scale_f32(radar_data,1/sqrtf(k),radar_ampl,8192);
				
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
					radar_ampl2[i] = radar_ampl[i] * mask;
				}
				 //取滤波后的峰值
				uint32_t index;
				arm_max_f32( radar_ampl2,8192,&radar_power[direction],&index);
				radar_value[direction] = index;
				if(index>0 && index<8191){
					float y1=radar_ampl2[index-1];
					float y2=radar_ampl2[index];
					float y3=radar_ampl2[index+1];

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
			memmove(radar_dist_filter,radar_dist_filter+1,2*4);
			memmove(radar_speed_filter,radar_speed_filter+1,2*4);
			radar_dist_filter[2]= radar_dist;
			radar_speed_filter[2]= radar_speed;
			float dist_med=medfilt3(radar_dist_filter),speed_med=medfilt3(radar_speed_filter);
		  // 互补滤波
			float coe = 1/(COMPLEMENTARY_FILTER_TimeCoe_SEC * RADAR_FRAMERATE);
			dist_filted = dist_med *coe + (dist_filted+speed_med/RADAR_FRAMERATE)*(1-coe);
			
			
			uint8_t signal_quality = 100.0 * MIN(radar_power[0],radar_power[1]);
			mavlink_message_t mavmsg;
			mavlink_msg_distance_sensor_pack(
				1, 
				MAV_COMP_ID_PERIPHERAL,
				&mavmsg,
				uwTick, 
				50,
				65500, 
				dist_filted*100, 
				MAV_DISTANCE_SENSOR_RADAR, MAV_COMP_ID_PERIPHERAL, 
				MAV_SENSOR_ROTATION_PITCH_270, UINT8_MAX,
				fov,fov,
				quaternion, 
				signal_quality
			);
			uint8_t buffer[MAVLINK_MAX_PACKET_LEN];
			int len = mavlink_msg_to_send_buffer((uint8_t*)&msg, &mavmsg);
			int len2 = sprintf(msg2, " %6d %3d %.2f %.2f\r\n",uwTick,signal_quality,dist_filted,speed_med);
			HAL_UART_Transmit_DMA(&huart2, (uint8_t*)&msg, len);
			HAL_UART_Transmit_DMA(&huart1, (uint8_t*)&msg2, len2);
		}
}