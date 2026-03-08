#include "radar_collector.h"
#include "main.h"
#include "LMX2491.h"
#include "ARW621.h"
#include <string.h>

// 外部变量
extern ADC_HandleTypeDef hadc1;
extern TIM_HandleTypeDef htim1;
extern TIM_HandleTypeDef htim6;
uint16_t adcbuf[2][RADAR_SAMPLE_COUNT];
volatile int adcbuf_Writing=0,radar_done=0;




void HAL_ADC_ConvCpltCallback(ADC_HandleTypeDef *hadc){
		adcbuf_Writing=1-adcbuf_Writing;
		radar_done = 1;
}
void HAL_TIM_PeriodElapsedCallback(TIM_HandleTypeDef *htim){
	if(htim->Instance == TIM1){
		HAL_ADC_Start_DMA(&hadc1,(uint32_t*)adcbuf[adcbuf_Writing],RADAR_SAMPLE_COUNT);
	}
}
// 初始化雷达采集器
void radar_collector_init(void)
{
	  ARW621_SetAtten_PLL(3);
	  ARW621_SetAtten_PA(0);
    // 初始化LMX2491锁相环
    init_LMX2491();
//		set_CW_frequency_LMX2491(5.45e9);
//		enable_CW_mode();
    // 启动定时器
    HAL_TIM_Base_Start_IT(&htim1);
    HAL_TIM_PWM_Start(&htim1, TIM_CHANNEL_1);
    HAL_TIM_Base_Start(&htim6);
	  // 配置扫频参数：起始频率5.3GHz，结束频率5.5GHz，上升时间10ms，下降时间100us
//    setup_ramp_0(PLL_FSTART, PLL_FSTOP, PLL_RAMPTIME_US, 2000);
//		enable_sweep_mode();
		HAL_GPIO_WritePin(PA_EN_GPIO_Port, PA_EN_Pin, GPIO_PIN_SET);
}

