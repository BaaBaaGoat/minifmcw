#!/usr/bin/env python3
"""
数据记录器解析工具
从SD卡数据文件中分离飞控数据和雷达数据
"""

import struct
import json
import numpy as np
import scipy.io as sio
from pathlib import Path
import pymavlink.dialects.v20.all as mavlink2
from tqdm import tqdm

# TLV协议定义
TLV_HEADER = 0x55AA
TLV_TYPE_MAVLINK = 0x01
TLV_TYPE_RADAR = 0x02

def calculate_crc16(data):
    """CRC16-CCITT计算函数（多项式0x1021，初始值0xFFFF）"""
    crc = 0xFFFF
    for byte in data:
        crc ^= (byte << 8)
        for _ in range(8):
            if crc & 0x8000:
                crc = ((crc << 1) ^ 0x1021) & 0xFFFF
            else:
                crc = (crc << 1) & 0xFFFF
    return crc

def convert_bytearray_to_list(obj):
    """递归地将bytearray转换为list of bytes（整数列表）"""
    if isinstance(obj, bytearray):
        return list(obj)
    elif isinstance(obj, bytes):
        return list(obj)
    elif isinstance(obj, dict):
        return {key: convert_bytearray_to_list(value) for key, value in obj.items()}
    elif isinstance(obj, list):
        return [convert_bytearray_to_list(item) for item in obj]
    elif isinstance(obj, tuple):
        return tuple(convert_bytearray_to_list(item) for item in obj)
    else:
        return obj

class DataLoader:
    """数据加载器"""
    
    def __init__(self, file_path):
        self.file_path = Path(file_path)
        self.raw_serial_data = []
        self.radar_data = []
        self.radar_timestamps = []
        
    def load_file(self):
        """加载数据文件"""
        print(f"Loading file: {self.file_path}")
        
        with open(self.file_path, 'rb') as f:
            data = f.read()
        
        pos = 0
        while pos < len(data):
            # 查找帧头
            header_pos = data.find(b'\xAA\x55', pos)
            if header_pos == -1:
                break
            
            # 检查是否有足够的数据（至少需要11字节头部）
            if header_pos + 11 > len(data):
                break
            
            # 读取TLV头部
            header = struct.unpack('<H', data[header_pos:header_pos+2])[0]
            if header != TLV_HEADER:
                pos = header_pos + 1
                continue
            
            # 读取数据类型
            data_type = data[header_pos + 2]
            
            # 读取时间戳
            timestamp = struct.unpack('<I', data[header_pos+3:header_pos+7])[0]
            
            # 读取数据长度
            data_len = struct.unpack('<I', data[header_pos+7:header_pos+11])[0]
            
            # 检查数据长度是否合理
            if data_len > 1000000:  # 最大1MB
                pos = header_pos + 1
                continue
            
            # 检查是否有足够的数据（11字节头部 + 数据长度 + 2字节校验码）
            if header_pos + 11 + data_len + 2 > len(data):
                break
            
            # 读取数据内容
            content = data[header_pos+11:header_pos+11+data_len]
            
            # 读取校验码
            crc_received = struct.unpack('<H', data[header_pos+11+data_len:header_pos+11+data_len+2])[0]
            
            # 计算校验码（对帧头到数据内容的所有字节）
            packet_without_crc = data[header_pos:header_pos+11+data_len]
            crc_calculated = calculate_crc16(packet_without_crc)
            
            # 验证校验码
            if crc_received != crc_calculated:
                print(f"Warning: CRC mismatch at position {header_pos}, expected {crc_calculated:04X}, got {crc_received:04X}")
                pos = header_pos + 1
                continue
            
            if data_type == TLV_TYPE_MAVLINK:
                # 飞控数据
                self.raw_serial_data.append({
                    'timestamp': timestamp,
                    'content': content
                })
            elif data_type == TLV_TYPE_RADAR:
                # 雷达数据
                if len(content) == 20000:  # 10000个uint16_t = 20000字节
                    radar_array = np.frombuffer(content, dtype=np.uint16)
                    self.radar_data.append(radar_array)
                    self.radar_timestamps.append(timestamp)
            
            pos = header_pos + 11 + data_len + 2  # 跳过校验码
        
        print(f"Loaded {len(self.raw_serial_data)} MAVLink packets")
        print(f"Loaded {len(self.radar_data)} radar frames")
    
    def parse_mavlink(self):
        """解析MAVLink数据"""
        print("Parsing MAVLink data...")
        
        mav = mavlink2.MAVLink(None)
        msgs = []
        
        for item in tqdm(self.raw_serial_data, desc="Parsing MAVLink"):
            timestamp = item['timestamp']
            content = item['content']
            
            # 创建MAVLink解析器
            i = 0
            while i < len(content):
                try:
                    msg = mav.parse_char(content[i:i+1])
                    if msg is not None:
                        # 转为json格式
                        msg_dict = msg.to_dict()
                        msg_dict['msg_name'] = msg.get_type()
                        msg_dict['timestamp'] = timestamp
                        # 将bytearray转换为list of bytes以便JSON序列化
                        msg_dict = convert_bytearray_to_list(msg_dict)
                        msgs.append(msg_dict)
                except Exception as e:
                    # 跳过无法解析的字节
                    pass
                i += 1
        
        return msgs
    
    def save_results(self, output_dir):
        """保存解析结果"""
        output_dir = Path(output_dir)
        output_dir.mkdir(parents=True, exist_ok=True)
        
        # 解析MAVLink数据
        mavlink_msgs = self.parse_mavlink()
        
        # 保存MAVLink数据为JSON
        mavlink_file = output_dir / f"{self.file_path.stem}_mavlink.json"
        with open(mavlink_file, 'w') as f:
            json.dump(mavlink_msgs, f, indent=2)
        print(f"Saved MAVLink data to {mavlink_file}")
        
        # 保存雷达数据为MAT文件
        if len(self.radar_data) > 0:
            radar_file = output_dir / f"{self.file_path.stem}_radar.mat"
            radar_array = np.array(self.radar_data)  # 二维数组
            timestamps = np.array(self.radar_timestamps)
            
            sio.savemat(radar_file, {
                'radar_data': radar_array,
                'timestamps': timestamps
            })
            print(f"Saved radar data to {radar_file}")
            print(f"  Radar data shape: {radar_array.shape}")
            print(f"  Timestamps shape: {timestamps.shape}")


def main():
    """主函数"""
    import argparse
    
    parser = argparse.ArgumentParser(description='Parse data logger files')
    parser.add_argument('input_file', help='Input data file path')
    parser.add_argument('-o', '--output', default='output', help='Output directory')
    
    args = parser.parse_args()
    
    # 加载数据
    loader = DataLoader(args.input_file)
    loader.load_file()
    
    # 保存结果
    loader.save_results(args.output)


if __name__ == '__main__':
    main()
