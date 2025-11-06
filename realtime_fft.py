import serial
import numpy as np
import matplotlib.pyplot as plt
from matplotlib.animation import FuncAnimation
import struct

# 串口配置
COM_PORT = 'COM7'
BAUD_RATE = 921600
BUFFER_SIZE = 20000  # 每次读取1024个uint16数据点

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
        except Exception as e:
            print(f"无法打开串口: {e}")
            raise
        
        # 数据缓冲区
        self.data_buffer = []
        
        # 创建图形
        self.fig, (self.ax1, self.ax2) = plt.subplots(2, 1, figsize=(12, 8))
        self.fig.suptitle('COM3 实时数据 FFT 分析', fontsize=14)
        
        # 初始化图表
        self.line1, = self.ax1.plot([], [], 'b-', linewidth=0.5)
        self.ax1.set_title('原始数据（去均值）')
        self.ax1.set_xlabel('采样点')
        self.ax1.set_ylabel('幅值')
        self.ax1.grid(True)
        self.ax1.set_xlim(0, BUFFER_SIZE)
        
        self.line2, = self.ax2.plot([], [], 'r-', linewidth=0.5)
        self.ax2.set_title('FFT 频谱')
        self.ax2.set_xlabel('频率点')
        self.ax2.set_ylabel('幅度')
        self.ax2.grid(True)
        self.ax2.set_xlim(0, 100)
        self.ax2.set_xlim(0, 32768*0.183)
        self.ax2.set_ylim(0, 3e6)
        
        plt.tight_layout()
        
    def read_data(self):
        """从串口读取BUFFER_SIZE个uint16数据"""
        try:
            # 读取 BUFFER_SIZE * 2 字节 (每个uint16占2字节)
            bytes_needed = BUFFER_SIZE * 2
            data_bytes = self.ser.read(bytes_needed)
            if len(data_bytes) == bytes_needed:
                # 将字节转换为uint16数组
                data = np.frombuffer(data_bytes, dtype=np.uint16).astype(np.float32)
                data=data[200:-100]
                data=data-np.mean(data)
                #data = data * np.hanning(len(data))
                return data
            else:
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
        
        # 计算FFT并取幅度
        fft_result = np.fft.fft(data_demeaned,65536)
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
                self.ax1.set_ylim(np.min(data_demeaned) * 1.1, np.max(data_demeaned) * 1.1)
                
                # 更新FFT图（只显示前半部分，因为FFT是对称的）
                fft_half = fft_magnitude[:len(fft_magnitude)//2]
                # 扫频速度 10ms/250MHz =25GHz/s
                # ADC频率2Msps fft后1个点=2Msps/65536=30.517hz
                # 30.517hz / (25GHz/s )= 1.22ns = 0.183m
                self.line2.set_data(np.array(range(len(fft_half)),dtype=np.float64)*0.183, fft_half)
                
                
                
                # 动态调整y轴范围（避免log(0)）
                fft_max = np.max(fft_half)
                fft_min = np.min(fft_half[fft_half > 0]) if np.any(fft_half > 0) else 1
                self.ax2.set_ylim(fft_min * 0.1, fft_max * 2)
        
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

