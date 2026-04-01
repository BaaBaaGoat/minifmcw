#include "AT7456E.h"
#include "main.h"

extern SPI_HandleTypeDef hspi1;
uint16_t VRAM[481];
static uint8_t SPI_read(uint8_t addr){
	uint8_t wbuf[2];
	uint8_t rbuf[2];
	wbuf[0]=addr;
  HAL_GPIO_WritePin(AT7456_CS_GPIO_Port, AT7456_CS_Pin, GPIO_PIN_RESET);
  HAL_SPI_TransmitReceive(&hspi1, wbuf, rbuf, 2, 1000);
  HAL_GPIO_WritePin(AT7456_CS_GPIO_Port, AT7456_CS_Pin, GPIO_PIN_SET);
  return rbuf[1];
}
static void SPI_write(uint8_t addr,uint8_t data){
	uint8_t wbuf[2];
	uint8_t rbuf[2];
	wbuf[0]=addr;
	wbuf[1]=data;
  HAL_GPIO_WritePin(AT7456_CS_GPIO_Port, AT7456_CS_Pin, GPIO_PIN_RESET);
  HAL_SPI_TransmitReceive(&hspi1, wbuf, rbuf, 2, 1000);
  HAL_GPIO_WritePin(AT7456_CS_GPIO_Port, AT7456_CS_Pin, GPIO_PIN_SET);
}

void AT7456E_Init(){
	
	
	
	HAL_GPIO_WritePin(AT7456_RESET_GPIO_Port,AT7456_RESET_Pin,GPIO_PIN_SET);
	HAL_Delay(100);
	SPI_write(0,0x08);	//enable display of OSD image
	HAL_Delay(1);
	int x=0;
	x = SPI_read(0xA0);	
	x = SPI_read(0xEC);	
	HAL_Delay(1);
	x &= 0xEF;
	SPI_write(0x6C,x);
	HAL_Delay(1);
	SPI_write(0,0x48);	//enable display of OSD image
	SPI_write(0x04,0x00);
}

void AT7456E_Flush(){
	static uint16_t rbuf2[481];
	VRAM[480] = 65535;
	SPI_write(0x05,0);//DMAH
	SPI_write(0x06,0);//DMAL
	SPI_write(0x04,0x01);
	
  HAL_GPIO_WritePin(AT7456_CS_GPIO_Port, AT7456_CS_Pin, GPIO_PIN_RESET);
  HAL_SPI_TransmitReceive_DMA(&hspi1,(void*) VRAM, (void*)rbuf2, 962);
}
void HAL_SPI_TxCpltCallback(SPI_HandleTypeDef *hspi){
  HAL_GPIO_WritePin(AT7456_CS_GPIO_Port, AT7456_CS_Pin, GPIO_PIN_SET);
}