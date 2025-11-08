#include "main.h"
#include "ARW621.h"
void ARW621_SetAtten(int atten){
	
		uint8_t txdata[1],rxdata[1];
		txdata[0]=(atten<<1) & 0x7E;
		HAL_GPIO_WritePin(ATT_CS_GPIO_Port,ATT_CS_Pin,GPIO_PIN_RESET);
		HAL_SPI_TransmitReceive(&hspi1,txdata,rxdata,1,100);
		HAL_GPIO_WritePin(ATT_CS_GPIO_Port,ATT_CS_Pin,GPIO_PIN_SET);
		HAL_Delay(2);
		HAL_GPIO_WritePin(ATT_CS_GPIO_Port,ATT_CS_Pin,GPIO_PIN_RESET);
}