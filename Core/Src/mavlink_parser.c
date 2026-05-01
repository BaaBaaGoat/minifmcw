#include "main.h"
#include "mavlink_parser.h"
#include "usbd_cdc_if.h"



int battery_remaining;//百分比
int current_battery;//电流 0.01A
int voltage;        // 电压 mV
int satellite_count;//卫星数量
int gps_fix_type;   // ＧＰＳ状态
int radar_alt;      // 雷达高度/cm
int radar_quality;  // 雷达信号质量0~100
int rtk_alt;        // RTK高度 mm
int rtk_lat,rtk_lon;// RTK经纬度 10^-7°
int rtk_vx,rtk_vy,rtk_vz;//RTK速度 cm/s
float altitude_relative;   // 气压高度 相对起飞点 单位米

extern UART_HandleTypeDef huart2;
void mavlink_handler(mavlink_message_t *msg) {
    switch(msg->msgid) {
        case MAVLINK_MSG_ID_BATTERY_STATUS:{
            mavlink_battery_status_t bat;
            mavlink_msg_battery_status_decode(msg, &bat);
						battery_remaining=bat.battery_remaining;
						current_battery=bat.current_battery;
						voltage=bat.voltages[0];
				}break;
        case MAVLINK_MSG_ID_ALTITUDE:{
            mavlink_altitude_t alt;
            mavlink_msg_altitude_decode(msg, &alt);
						altitude_relative=alt.altitude_relative;
				}break;
            
        case MAVLINK_MSG_ID_GPS_RAW_INT:{
            mavlink_gps_raw_int_t gps;
            mavlink_msg_gps_raw_int_decode(msg, &gps);
            satellite_count = gps.satellites_visible;
            gps_fix_type = gps.fix_type;
				}break;
            
//        case MAVLINK_MSG_ID_DISTANCE_SENSOR:{
//            mavlink_distance_sensor_t dist;
//            mavlink_msg_distance_sensor_decode(msg, &dist);
//            radar_alt = dist.current_distance;
//            radar_quality = dist.signal_quality;
//				}break;
            
        case MAVLINK_MSG_ID_GLOBAL_POSITION_INT:{
            mavlink_global_position_int_t pos;
            mavlink_msg_global_position_int_decode(msg, &pos);
            rtk_alt = pos.relative_alt;
						rtk_lat = pos.lat;
						rtk_lon = pos.lon;
						rtk_vx = pos.vx;
						rtk_vy = pos.vy;
						rtk_vz = pos.vz;
				}break;
            
    }
}

void OnMavlink(char* data,int len){
	mavlink_message_t msg;
	mavlink_status_t r_mavlink_status;
	static uint8_t buf[512];
	for(int i=0;i<len;i++){
		if(mavlink_parse_char(0, data[i], &msg,&r_mavlink_status)){
			mavlink_handler(&msg);
		}
	}
}

void commit_distsensor(float dist_final,int quality_final,MAV_DISTANCE_SENSOR mode){
	const float quaternion[4]={0,0,0,0};// 天线用安装角度常量而非四元数定义方向
	const float fov = 30*3.14/180; // HFSS给出的天线first null beamwidth
	char msg[MAVLINK_MAX_PACKET_LEN];

	radar_alt=dist_final*100;
	radar_quality=quality_final;
	
	mavlink_message_t mavmsg;
	mavlink_msg_distance_sensor_pack(
		1, 
		MAV_COMP_ID_PERIPHERAL,
		&mavmsg,
		uwTick, 
		50,
		50000, 
		dist_final*100, 
		mode, MAV_COMP_ID_PERIPHERAL, 
		MAV_SENSOR_ROTATION_PITCH_270, UINT8_MAX,
		fov,fov,
		quaternion, 
		quality_final
	);
	uint8_t buffer[MAVLINK_MAX_PACKET_LEN];
	int len = mavlink_msg_to_send_buffer((uint8_t*)&msg, &mavmsg);
	HAL_UART_Transmit(&huart2, (uint8_t*)&msg, len,100);
}