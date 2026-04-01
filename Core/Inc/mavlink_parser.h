#include "stdint.h"

#include <common/mavlink.h>
#include <common/common.h>
#include <common/mavlink_msg_distance_sensor.h>
#include <common/mavlink_msg_battery_status.h>
#include <common/mavlink_msg_altitude.h>
#include <standard/mavlink_msg_global_position_int.h>
#include <common/mavlink_msg_gps_raw_int.h>
#include <common/mavlink_msg_statustext.h>
#include <common/mavlink_msg_distance_sensor.h>

extern int battery_remaining;//百分比
extern int current_battery;//电流 0.01A
extern int voltage;        // 电压 mV
extern int satellite_count;//卫星数量
extern int gps_fix_type;   // ???
extern int radar_alt;      // 雷达高度/cm
extern int radar_quality;  // 雷达信号质量0~100
extern int rtk_alt;        // RTK高度 mm
extern int rtk_lat,rtk_lon;// RTK经纬度 10^-7°
extern int rtk_vx,rtk_vy,rtk_vz;//RTK速度 cm/s
extern float altitude_relative;   // 气压高度 相对起飞点 单位米


void OnMavlink(char* data,int len);
void commit_distsensor(float dist_final,int quality_final,MAV_DISTANCE_SENSOR mode);