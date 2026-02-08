#!/usr/bin/env python
# -*- coding: utf-8 -*-
"""
从两个JSON文件提取GPS和气压计数据，保存为MATLAB mat文件
"""

import json
import numpy as np
from scipy.io import savemat
import os

def extract_data_from_json(json_file):
    """从JSON文件中提取GPS_RAW_INT和ALTITUDE数据"""

    with open(json_file, 'r', encoding='utf-8') as f:
        data = json.load(f)

    gps_data = []
    altitude_data = []

    for msg in data:
        msg_type = msg.get("mavpackettype")

        if msg_type == "GPS_RAW_INT":
            gps_data.append({
                'timestamp': msg.get('timestamp'),
                'time_usec': msg.get('time_usec'),
                'fix_type': msg.get('fix_type'),
                'lat': msg.get('lat'),
                'lon': msg.get('lon'),
                'alt': msg.get('alt'),
                'eph': msg.get('eph'),
                'epv': msg.get('epv'),
                'vel': msg.get('vel'),
                'cog': msg.get('cog'),
                'satellites_visible': msg.get('satellites_visible'),
            })

        elif msg_type == "ALTITUDE":
            altitude_data.append({
                'timestamp': msg.get('timestamp'),
                'time_usec': msg.get('time_usec'),
                'altitude_monotonic': msg.get('altitude_monotonic'),
                'altitude_amsl': msg.get('altitude_amsl'),
                'altitude_local': msg.get('altitude_local'),
                'altitude_relative': msg.get('altitude_relative'),
                'altitude_terrain': msg.get('altitude_terrain'),
                'bottom_clearance': msg.get('bottom_clearance'),
            })

    return gps_data, altitude_data


def convert_to_arrays(gps_data, altitude_data):
    """将数据转换为numpy数组"""

    # GPS数据转换
    if gps_data:
        gps_array = np.array([
            [d['timestamp'] for d in gps_data],
            [d['time_usec'] for d in gps_data],
            [d['fix_type'] for d in gps_data],
            [d['lat'] for d in gps_data],
            [d['lon'] for d in gps_data],
            [d['alt'] for d in gps_data],
            [d['eph'] for d in gps_data],
            [d['epv'] for d in gps_data],
            [d['vel'] for d in gps_data],
            [d['cog'] for d in gps_data],
            [d['satellites_visible'] for d in gps_data],
        ], dtype=object)

        gps_dict = {
            'timestamp': np.array([d['timestamp'] for d in gps_data]),
            'time_usec': np.array([d['time_usec'] for d in gps_data]),
            'fix_type': np.array([d['fix_type'] for d in gps_data]),
            'lat': np.array([d['lat'] for d in gps_data]),
            'lon': np.array([d['lon'] for d in gps_data]),
            'alt': np.array([d['alt'] for d in gps_data]),
            'eph': np.array([d['eph'] for d in gps_data]),
            'epv': np.array([d['epv'] for d in gps_data]),
            'vel': np.array([d['vel'] for d in gps_data]),
            'cog': np.array([d['cog'] for d in gps_data]),
            'satellites_visible': np.array([d['satellites_visible'] for d in gps_data]),
        }
    else:
        gps_dict = {}

    # 气压计数据转换
    if altitude_data:
        altitude_dict = {
            'timestamp': np.array([d['timestamp'] for d in altitude_data]),
            'time_usec': np.array([d['time_usec'] for d in altitude_data]),
            'altitude_monotonic': np.array([d['altitude_monotonic'] for d in altitude_data]),
            'altitude_amsl': np.array([d['altitude_amsl'] for d in altitude_data]),
            'altitude_local': np.array([d['altitude_local'] for d in altitude_data]),
            'altitude_relative': np.array([d['altitude_relative'] for d in altitude_data]),
            'altitude_terrain': np.array([d['altitude_terrain'] for d in altitude_data]),
            'bottom_clearance': np.array([d['bottom_clearance'] for d in altitude_data]),
        }
    else:
        altitude_dict = {}

    return gps_dict, altitude_dict


def main():
    # 定义输入文件
    json_files = [
        "260208外场试验_mavlink.json",
        "260208外场试验2_mavlink.json"
    ]

    # 为每个JSON文件生成一个mat文件
    for json_file in json_files:
        if not os.path.exists(json_file):
            print(f"警告: 文件 {json_file} 不存在")
            continue

        print(f"正在处理: {json_file}")
        gps_data, altitude_data = extract_data_from_json(json_file)
        print(f"  提取GPS数据: {len(gps_data)} 条")
        print(f"  提取ALTITUDE数据: {len(altitude_data)} 条")

        # 转换为numpy数组
        gps_dict, altitude_dict = convert_to_arrays(gps_data, altitude_data)

        # 生成输出文件名（替换.json为.mat）
        output_file = json_file.replace('_mavlink.json', '_gps_altitude.mat')

        # 由于mat文件格式的限制，我们需要分别保存GPS和ALTITUDE数据
        save_dict = {}

        # 添加GPS数据
        for key, value in gps_dict.items():
            save_dict[f'gps_{key}'] = value

        # 添加ALTITUDE数据
        for key, value in altitude_dict.items():
            save_dict[f'altitude_{key}'] = value

        savemat(output_file, save_dict)
        print(f"  数据已保存到: {output_file}\n")


if __name__ == "__main__":
    main()
