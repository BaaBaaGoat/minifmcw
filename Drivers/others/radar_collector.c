#include "radar_collector.h"
#include "main.h"
#include "LMX2491.h"
#include "ARW621.h"
#include <string.h>

// 外部变量
extern ADC_HandleTypeDef hadc1;
extern TIM_HandleTypeDef htim1;
extern TIM_HandleTypeDef htim6;
uint16_t adcbuf[RADAR_SAMPLE_COUNT];
volatile uint8_t adc_done;


void HAL_ADC_ConvCpltCallback(ADC_HandleTypeDef *hadc){
	adc_done = 1;
//	HAL_GPIO_WritePin(PA_EN_GPIO_Port,PA_EN_Pin,GPIO_PIN_RESET);
}
void HAL_TIM_PeriodElapsedCallback(TIM_HandleTypeDef *htim){
	if(htim->Instance == TIM1){
		if(adc_done == 0)HAL_ADC_Start_DMA(&hadc1,(uint32_t*)adcbuf,10000);
	}
}
// 初始化雷达采集器
void radar_collector_init(void)
{
	  ARW621_SetAtten_PLL(3);
	  ARW621_SetAtten_PA(0);
    // 初始化LMX2491锁相环
    init_LMX2491();
		set_CW_frequency_LMX2491(5.45e9);enable_CW_mode();
    HAL_GPIO_WritePin(PA_EN_GPIO_Port, PA_EN_Pin, GPIO_PIN_SET);
//		HAL_Delay(100);
 //   HAL_GPIO_WritePin(PA_EN_GPIO_Port, PA_EN_Pin, GPIO_PIN_RESET);
//	while(1);
    // 启动定时器
    HAL_TIM_Base_Start_IT(&htim1);
    HAL_TIM_PWM_Start(&htim1, TIM_CHANNEL_1);
    HAL_TIM_Base_Start(&htim6);
    

//  配置扫频参数：起始频率5.3GHz，结束频率5.5GHz，上升时间10ms，下降时间100us
    setup_ramp_0(5.25e9, 5.75e9, 10000, 100);enable_sweep_mode();
    // 初始化完成标志
    adc_done = 0;
}

// 检查是否应该采集雷达数据
bool radar_collector_should_collect(uint32_t last_collect_time)
{
    uint32_t current_time = HAL_GetTick();
    return ((current_time - last_collect_time) >= RADAR_INTERVAL_MS);
}

// 采集雷达数据
// buffer: 输出缓冲区，必须至少RADAR_SAMPLE_COUNT个uint16_t
// timestamp: 输出时间戳
// 返回: true表示采集成功，false表示失败
bool radar_collector_collect(uint16_t *buffer, uint32_t *timestamp)
{
    if (buffer == NULL || timestamp == NULL)
    {
        return false;
    }
    
    // 使能PA
    HAL_GPIO_WritePin(PA_EN_GPIO_Port, PA_EN_Pin, GPIO_PIN_SET);
    HAL_Delay(10);
    
    // 启动ADC采集
    adc_done = 0;
    // 等待采集完成
    uint32_t timeout = HAL_GetTick();
    while (adc_done == 0)
    {
        if ((HAL_GetTick() - timeout) > 1000)  // 1秒超时
        {
            return false;
        }
        HAL_Delay(1);
    }
    
    // 复制数据到输出缓冲区
    memcpy(buffer, adcbuf, RADAR_SAMPLE_COUNT * sizeof(uint16_t));
    
    // 获取时间戳
    *timestamp = HAL_GetTick();
    
    return true;
}

