import serial
import numpy as np
import matplotlib.pyplot as plt
from matplotlib.animation import FuncAnimation
import struct

# 串口配置
COM_PORT = 'COM26'
BAUD_RATE = 921600
SAMPLE_COUNT = 16384  # 每个数据包的样本数量
DATA_SIZE = SAMPLE_COUNT * 2  # 数据大小（字节）：10000个uint16 = 20000字节
FRAME_HEADER = bytes([0xFA,0xCE,0x5B,0x00,0xB8,0xA9,0xF5,0x00])  # 帧头：DEADBEEF

class SerialFFTPlotter:
    def __init__(self):
        # 初始化串口
        try:
            self.ser = serial.Serial(
                port=COM_PORT,
                baudrate=BAUD_RATE,
                bytesize=serial.EIGHTBITS,
                parity=serial.PARITY_NONE,
                stopbits=serial.STOPBITS_ONE,
                timeout=0.1
            )
            print(f"成功打开串口 {COM_PORT}，波特率: {BAUD_RATE}")
            print(f"帧头: DEADBEEF (0xDE 0xAD 0xBE 0xEF)")
            print(f"数据包大小: {DATA_SIZE} 字节 ({SAMPLE_COUNT} 个样本)")
        except Exception as e:
            print(f"无法打开串口: {e}")
            raise
        
        # 数据缓冲区（用于帧同步）
        self.rx_buffer = bytearray()
        self.rx_buffer_max_size = DATA_SIZE * 2  # 最大缓冲区大小
        
        # 创建图形
        self.fig, (self.ax1, self.ax2) = plt.subplots(2, 1, figsize=(12, 8))
        self.fig.suptitle(f'{COM_PORT} 实时数据 FFT 分析 (帧头: DEADBEEF)', fontsize=14)
        
        # 初始化图表
        self.line1, = self.ax1.plot([], [], 'b-', linewidth=0.5)
        self.ax1.set_title('原始数据（去均值）')
        self.ax1.set_xlabel('采样点')
        self.ax1.set_ylabel('幅值')
        self.ax1.grid(True)
        self.ax1.set_xlim(0, SAMPLE_COUNT)
        self.ax1.set_ylim(-32768,32768)
        
        self.line2, = self.ax2.plot([], [], 'r-', linewidth=0.5)
        self.ax2.set_title('FFT 频谱')
        self.ax2.set_xlabel('频率点')
        self.ax2.set_ylabel('幅度')
        self.ax2.grid(True)
        #self.ax2.set_xlim(0, 32768)
        self.ax2.set_xlim(0, 32768)
        #self.ax2.set_xlim(0, 32768*0.183)
        self.ax2.set_ylim(1, 1e7)
        # 设置ax2为对数坐标（y轴对数坐标，适合FFT频谱展示）
        #self.ax2.set_yscale('log')
        
        plt.tight_layout()
        
        # 统计信息
        self.packet_count = 0
        self.lost_packets = 0
        
    def find_frame_header(self, buffer):
        """在缓冲区中查找帧头位置"""
        try:
            idx = buffer.find(FRAME_HEADER)
            return idx
        except:
            return -1
    
    def read_data(self):
        """从串口读取数据包（带帧头识别）"""
        try:
            # 读取可用数据
            if self.ser.in_waiting > 0:
                new_data = self.ser.read(self.ser.in_waiting)
                self.rx_buffer.extend(new_data)
                
                # # 限制缓冲区大小，避免内存溢出
                # if len(self.rx_buffer) > self.rx_buffer_max_size:
                #     # 如果缓冲区太大，尝试找到最近的帧头
                #     header_pos = self.find_frame_header(self.rx_buffer[-self.rx_buffer_max_size:])
                #     if header_pos >= 0:
                #         self.rx_buffer = self.rx_buffer[-self.rx_buffer_max_size + header_pos:]
                #     else:
                #         # 如果找不到帧头，清空缓冲区
                #         self.rx_buffer = bytearray()
            
            # 在缓冲区中查找帧头
            if len(self.rx_buffer) > DATA_SIZE+4:
                header_pos = self.find_frame_header(self.rx_buffer[:-DATA_SIZE])
            else:header_pos=-1
            
            if header_pos >= 0:
                # 找到帧头，检查是否有完整的数据包
                packet_start = header_pos + len(FRAME_HEADER)
                packet_end = packet_start + DATA_SIZE
                
                if len(self.rx_buffer) >= packet_end:
                    # 提取数据部分
                    data_bytes = self.rx_buffer[packet_start:packet_end]
                    
                    # 移除已处理的数据（保留一些数据以防帧头被分割）
                    if packet_end > len(FRAME_HEADER):
                        self.rx_buffer = self.rx_buffer[packet_end - len(FRAME_HEADER):]
                    else:
                        self.rx_buffer = bytearray()
                    
                    # 将字节转换为uint16数组
                    if len(data_bytes) == DATA_SIZE:
                        data = np.frombuffer(data_bytes, dtype=np.uint16).astype(np.float32)
                        self.packet_count += 1
                        return data
                    else:
                        self.lost_packets += 1
                        return None
                else:
                    # 数据包不完整，等待更多数据
                    return None
            else:
                # 未找到帧头，清理缓冲区（保留最后几个字节以防帧头被分割）
                if len(self.rx_buffer) > len(FRAME_HEADER) + DATA_SIZE:
                    self.rx_buffer = self.rx_buffer[-(len(FRAME_HEADER) + DATA_SIZE):]
                return None
                
        except Exception as e:
            print(f"读取数据出错: {e}")
            return None
    
    def process_data(self, data):
        """处理数据：去均值 + FFT"""
        if data is None or len(data) == 0:
            return None, None
        
        # 去均值
        data_demeaned = data - np.mean(data)
        print(data_demeaned[:10])
        data_demeaned=data_demeaned[500:-500]
        # 可选：应用窗函数
        
        # 计算FFT并取幅度
        fft_result = np.fft.fft(data_demeaned.copy() * np.hanning(len(data_demeaned)), 65536)
        fft_magnitude = np.abs(fft_result)
        
        return data_demeaned, fft_magnitude
    
    def update_plot(self, frame):
        """更新绘图的回调函数"""
        # 读取新数据
        data = self.read_data()
        
        if data is not None:
            # 处理数据
            data_demeaned, fft_magnitude = self.process_data(data)
            
            if data_demeaned is not None:
                # 更新原始数据图
                self.line1.set_data(range(len(data_demeaned)), data_demeaned)
                #self.ax1.set_ylim(np.min(data_demeaned) * 1.1, np.max(data_demeaned) * 1.1)
                
                # 更新FFT图（只显示前半部分，因为FFT是对称的）
                fft_half = fft_magnitude[:len(fft_magnitude)//2]
                # 扫频速度 10ms/250MHz =25GHz/s
                # ADC频率2Msps fft每1个点=2Msps/65536=30.517hz
                # 30.517hz / (25GHz/s )= 1.22ns = 0.183m
                self.line2.set_data(np.array(range(len(fft_half)), dtype=np.float64) , fft_half)
                
                # 动态调整y轴范围（避免log(0)）
                fft_max = np.max(fft_half)
                fft_min = np.min(fft_half[fft_half > 0]) if np.any(fft_half > 0) else 1
                #self.ax2.set_ylim(fft_min * 0.1, fft_max * 2)
                
                # 更新标题显示统计信息
                if self.packet_count % 10 == 0:  # 每10个包更新一次
                    self.fig.suptitle(
                        f'{COM_PORT} 实时数据 FFT 分析 | '
                        f'接收包数: {self.packet_count} | '
                        f'丢失包数: {self.lost_packets}',
                        fontsize=12
                    )
        
        return self.line1, self.line2
    
    def start(self):
        """开始实时绘图"""
        # 创建动画，每50ms更新一次
        ani = FuncAnimation(
            self.fig, 
            self.update_plot, 
            interval=50,  # 更新间隔(毫秒)
            blit=True,
            cache_frame_data=False
        )
        plt.show()
    
    def close(self):
        """关闭串口"""
        if self.ser.is_open:
            self.ser.close()
            print("串口已关闭")

def main():
    try:
        plotter = SerialFFTPlotter()
        plotter.start()
    except KeyboardInterrupt:
        print("\n程序被用户中断")
    except Exception as e:
        print(f"程序出错: {e}")
    finally:
        if 'plotter' in locals():
            plotter.close()

if __name__ == "__main__":
    main()
