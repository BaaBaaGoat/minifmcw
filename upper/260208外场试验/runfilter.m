clear;clc;
%% 读取数据
load 260208外场试验_radar.mat
radar_data_raw = radar_data;
radar_data=double(radar_data);
%% 去掉PLL锁定前的数据
radar_data=radar_data(:,129:end);
%% 去掉ADC直流偏置
radar_data=radar_data-mean(radar_data,2);
%% 做FFT
radar_data=abs(fft(radar_data .*hanning(size(radar_data,2))',16384,2));
radar_data=radar_data(:,1:8192);%去掉负频率

%% 消除直流(来源于近距离直接耦合)
k=1-exp(-(1:size(radar_data,2))/10);
radar_data=radar_data.*k;
%% 归一化读数
radar_data=radar_data./sum(radar_data.^2,2).^0.5;
%% 计算FFT Bin与距离的对应关系
freq = 1e6 * (0:8192)./16384;
dFdT = 500e6 / 0.010;
time = freq / dFdT;
dist = time .* 1.5e8;
%% 高度判决逻辑
radar_value = zeros(size(radar_data,1),1);
radar_dist = zeros(size(radar_data,1),1);
temp2=0;
for i=1:size(radar_data,1)
    filtered = radar_data(i,:);
    % 连续性滤波
    if i>1
        mask=(0.1 + 0.9*exp(-((1:length(filtered)) - radar_value(i-1)).^2/23.^2));
        filtered = filtered .* mask;
    end
    % 取滤波后的峰值
    [~,temp] = max(filtered);
    radar_value(i) = temp;
    radar_dist(i) = dist(radar_value(i));
    % 注入故障 检查能否恢复
    % if(i==200)radar_value(i)=0;end
end
%% 显示结果
clf
plot(radar_dist)
xlabel 序号
ylabel 距离/m