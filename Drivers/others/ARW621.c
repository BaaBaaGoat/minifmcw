#include "main.h"
#include "ARW621.h"
void ARW621_SetAtten_PLL(int atten){
		
		uint8_t att_val=(atten<<1) & 0x7E;
		for(int i=0;i<8;i++){
			
			HAL_Delay(1);
			HAL_GPIO_WritePin(ATTEN_DATA_GPIO_Port, ATTEN_DATA_Pin, (att_val>>(i))&1);
			HAL_Delay(1);
			HAL_GPIO_WritePin(ATTEN_CLK_GPIO_Port, ATTEN_CLK_Pin, GPIO_PIN_SET);
			HAL_Delay(1);
			HAL_GPIO_WritePin(ATTEN_CLK_GPIO_Port, ATTEN_CLK_Pin, GPIO_PIN_RESET);
			HAL_Delay(1);
		}
		HAL_Delay(1);
    HAL_GPIO_WritePin(ATTEN_LE1_GPIO_Port, ATTEN_LE1_Pin, GPIO_PIN_SET);
		HAL_Delay(1);
    HAL_GPIO_WritePin(ATTEN_LE1_GPIO_Port, ATTEN_LE1_Pin, GPIO_PIN_RESET);
    
		
		
}
void ARW621_SetAtten_PA(int atten){
		
		uint8_t att_val=(atten<<1) & 0x7E;
		for(int i=0;i<8;i++){
			
			HAL_Delay(1);
			HAL_GPIO_WritePin(ATTEN_DATA_GPIO_Port, ATTEN_DATA_Pin, (att_val>>(i))&1);
			HAL_Delay(1);
			HAL_GPIO_WritePin(ATTEN_CLK_GPIO_Port, ATTEN_CLK_Pin, GPIO_PIN_SET);
			HAL_Delay(1);
			HAL_GPIO_WritePin(ATTEN_CLK_GPIO_Port, ATTEN_CLK_Pin, GPIO_PIN_RESET);
			HAL_Delay(1);
		}
		HAL_Delay(1);
    HAL_GPIO_WritePin(ATTEN_LE2_GPIO_Port, ATTEN_LE2_Pin, GPIO_PIN_SET);
		HAL_Delay(1);
    HAL_GPIO_WritePin(ATTEN_LE2_GPIO_Port, ATTEN_LE2_Pin, GPIO_PIN_RESET);
    
		
		
}