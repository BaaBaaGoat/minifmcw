#include "main.h"
extern SPI_HandleTypeDef hspi1;
long long R_FREQ = 20e6; //reference frequency in kHz - only in CW mode

void send_LMX2491(unsigned int addr, unsigned int data)
{
	uint8_t txdata[3],rxdata[3];
	txdata[0]=0;txdata[1]=addr;txdata[2]=data;
	HAL_GPIO_WritePin(PLL_CS_GPIO_Port,PLL_CS_Pin,GPIO_PIN_RESET);
	HAL_SPI_TransmitReceive(&hspi1,txdata,rxdata,3,100);
	HAL_GPIO_WritePin(PLL_CS_GPIO_Port,PLL_CS_Pin,GPIO_PIN_SET);
}

void init_LMX2491(void)
{
		send_LMX2491(2,0x05);// power up, ignore CE, reset the device
		HAL_Delay(10);
		send_LMX2491(2,0x01);// reset off
		send_LMX2491(141,0x00);
		send_LMX2491(140,0x01);
		send_LMX2491(139,0xF4);
		send_LMX2491(138,0x00);
		send_LMX2491(137,0x00);
		send_LMX2491(136,0x00);
		send_LMX2491(135,0x00);
		send_LMX2491(134,0x00);
		send_LMX2491(133,0x01);
		send_LMX2491(132,0xF4);
		send_LMX2491(131,0x00);
		send_LMX2491(130,0x00);
		send_LMX2491(129,0x00);
		send_LMX2491(128,0x00);
		send_LMX2491(127,0x00);
		send_LMX2491(126,0x01);
		send_LMX2491(125,0xF4);
		send_LMX2491(124,0x00);
		send_LMX2491(123,0x00);
		send_LMX2491(122,0x00);
		send_LMX2491(121,0x00);
		send_LMX2491(120,0x00);
		send_LMX2491(119,0x01);
		send_LMX2491(118,0xF4);
		send_LMX2491(117,0x00);
		send_LMX2491(116,0x00);
		send_LMX2491(115,0x00);
		send_LMX2491(114,0x00);
		send_LMX2491(113,0x00);
		send_LMX2491(112,0x01);
		send_LMX2491(111,0xF4);
		send_LMX2491(110,0x00);
		send_LMX2491(109,0x00);
		send_LMX2491(108,0x00);
		send_LMX2491(107,0x00);
		send_LMX2491(106,0x08);
		send_LMX2491(105,0x01);
		send_LMX2491(104,0xF4);
		send_LMX2491(103,0x3F);
		send_LMX2491(102,0xF5);
		send_LMX2491(101,0xC2);
		send_LMX2491(100,0x8E);
		send_LMX2491(99	,0x08);
		send_LMX2491(98	,0x00);
		send_LMX2491(97	,0x32);
		send_LMX2491(96	,0x3F);
		send_LMX2491(95	,0x00);
		send_LMX2491(94	,0x00);
		send_LMX2491(93	,0xD8);
		send_LMX2491(92	,0x24);
		send_LMX2491(91	,0xC3);
		send_LMX2491(90	,0x50);
		send_LMX2491(89	,0x00);
		send_LMX2491(88	,0x00);
		send_LMX2491(87	,0x1A);
		send_LMX2491(86	,0x36);
		send_LMX2491(85	,0x00);
		send_LMX2491(84	,0x00);
		send_LMX2491(83	,0x00);
		send_LMX2491(82	,0x96);
		send_LMX2491(81	,0x00);
		send_LMX2491(80	,0x00);
		send_LMX2491(79	,0x00);
		send_LMX2491(78	,0xCE);
		send_LMX2491(77	,0x00);
		send_LMX2491(76	,0x00);
		send_LMX2491(75	,0x00);
		send_LMX2491(74	,0x00);
		send_LMX2491(73	,0x00);
		send_LMX2491(72	,0x00);
		send_LMX2491(71	,0x00);
		send_LMX2491(70	,0x08);
		send_LMX2491(69	,0x00);
		send_LMX2491(68	,0x32);
		send_LMX2491(67	,0x00);
		send_LMX2491(66	,0x00);
		send_LMX2491(65	,0x00);
		send_LMX2491(64	,0x00);
		send_LMX2491(63	,0x32);
		send_LMX2491(62	,0x00);
		send_LMX2491(61	,0x00);
		send_LMX2491(60	,0x00);
		send_LMX2491(59	,0x00);
		send_LMX2491(58	,0x11);
		send_LMX2491(57	,0x00);
		send_LMX2491(45	,0x00);
		send_LMX2491(44	,0x00);
		send_LMX2491(43	,0x00);
		send_LMX2491(42	,0x00);
		send_LMX2491(41	,0x00);
		send_LMX2491(40	,0x00);
		send_LMX2491(39	,0x3A);
		send_LMX2491(38	,0x52);
		send_LMX2491(37	,0x10);
		send_LMX2491(36	,0x0F);
		send_LMX2491(35	,0x41);
		send_LMX2491(34	,0x04);
		send_LMX2491(33	,0x20);
		send_LMX2491(32	,0x00);
		send_LMX2491(31	,0x32);
		send_LMX2491(30	,0x0A);
		send_LMX2491(29	,0x00);
		send_LMX2491(28	,0x01);
		send_LMX2491(27	,0x08);
		send_LMX2491(26	,0x00);
		send_LMX2491(25	,0x04);
		send_LMX2491(24	,0x00);
		send_LMX2491(23	,0x00);
		send_LMX2491(22	,0x00);
		send_LMX2491(21	,0x00);
		send_LMX2491(20	,0x00);
		send_LMX2491(19	,0x00);
		send_LMX2491(18	,0x4C);
		send_LMX2491(17	,0x04);
		send_LMX2491(16	,0x1A);
		send_LMX2491(15	,0x00);
		send_LMX2491(14	,0x00);
		send_LMX2491(13	,0x00);
		send_LMX2491(12	,0x00);
		send_LMX2491(11	,0x00);
		send_LMX2491(10	,0x00);
		send_LMX2491(9	,0x00);
		send_LMX2491(8	,0x00);
		send_LMX2491(7	,0x00);
		send_LMX2491(6	,0x00);
		send_LMX2491(5	,0x00);
		send_LMX2491(4	,0x00);
		send_LMX2491(3	,0x00);
		send_LMX2491(2	,0x01);
		send_LMX2491(1	,0x00);
		send_LMX2491(0	,0x18);
}



// first set up Ramp 0 and Ramp 1
void enable_sweep_mode(void)
{
	send_LMX2491(58,0x11);
}

void enable_CW_mode(void)
{
	send_LMX2491(58,0x10); // disable sweep settings - CW mode
}

void set_CW_frequency_LMX2491(float frequency)
{
		float f = frequency / 5e6;
		int integer = f;
	
	
    send_LMX2491(17,(integer>>8) &0xff);
    send_LMX2491(16,(integer)    &0xff);
	
	
		f-=integer;
		f*=16777216;
		integer = f;
    send_LMX2491(21,(integer>>16)&0xff);
    send_LMX2491(20,(integer>>8) &0xff);
    send_LMX2491(19,(integer)    &0xff);
    return ;
}

void setup_ramp_0(float F_start, float F_stop, float ramp_up_length_us,float ramp_down_length_us)
{
	set_CW_frequency_LMX2491(F_start);
	uint32_t sweeptime_up = 5 * ramp_up_length_us;
	uint32_t sweeptime_down = 5 * ramp_down_length_us;
	
	
	float f_step = 16777216.0 * (F_stop - F_start)/5e6;
	int32_t sweepstep_up = f_step / sweeptime_up;
	int32_t sweepstep_down = -f_step / sweeptime_down;
	

	send_LMX2491(91,(sweeptime_up>>8) & 0xFF);
	send_LMX2491(90,(sweeptime_up) & 0xFF);
	send_LMX2491(105,(sweeptime_down>>8) & 0xFF);
	send_LMX2491(104,(sweeptime_down) & 0xFF);
	
	send_LMX2491(89,(sweepstep_up>>24) & 0x3F);
	send_LMX2491(88,(sweepstep_up>>16) & 0xFF);
	send_LMX2491(87,(sweepstep_up>>8) & 0xFF);
	send_LMX2491(86,(sweepstep_up) & 0xFF);
	
	send_LMX2491(103,(sweepstep_down>>24) & 0x3F);
	send_LMX2491(102,(sweepstep_down>>16) & 0xFF);
	send_LMX2491(101,(sweepstep_down>>8) & 0xFF);
	send_LMX2491(100,(sweepstep_down) & 0xFF);
	
}
// print_result 1 = true, 0 = false
// output 0 - OK (LOCKED), 1 - ERROR (UNLOCKED)
int read_lock_status_LMX2491(char print_result)
{
	return HAL_GPIO_ReadPin(PLL_MOD_GPIO_Port,PLL_MOD_Pin);
}
