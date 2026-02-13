"""
USB采集卡视频源截图模块
用于从USB 3.0采集卡捕获屏幕画面并保存为JPG图片
"""

import cv2
import os
from datetime import datetime


class VideoCapture:
    """视频采集器类"""
    
    def __init__(self, device_index=0):
        """
        初始化视频采集器
        
        Args:
            device_index: 视频设备索引，默认为0
        """
        self.device_index = device_index
        self.cap = None
    
    def connect(self):
        """连接视频源"""
        self.cap = cv2.VideoCapture(self.device_index)
        if not self.cap.isOpened():
            raise ConnectionError(f"无法连接视频设备 {self.device_index}")
        
        # 获取视频源信息
        width = int(self.cap.get(cv2.CAP_PROP_FRAME_WIDTH))
        height = int(self.cap.get(cv2.CAP_PROP_FRAME_HEIGHT))
        fps = self.cap.get(cv2.CAP_PROP_FPS)
        print(f"已连接视频源: {width}x{height} @ {fps}fps")
        return True
    
    def disconnect(self):
        """断开视频源连接"""
        if self.cap is not None:
            self.cap.release()
            self.cap = None
            print("已断开视频源连接")
    
    def capture_frame(self):
        """
        捕获一帧画面
        
        Returns:
            numpy.ndarray: 捕获的图像帧（BGR格式），失败返回None
        """
        if self.cap is None or not self.cap.isOpened():
            print("错误: 视频源未连接")
            return None
        
        ret, frame = self.cap.read()
        if not ret:
            print("错误: 无法读取视频帧")
            return None
        
        return frame
    
    def save_screenshot(self, frame, save_dir="screenshots", filename=None):
        """
        保存截图到本地JPG文件
        
        Args:
            frame: 图像帧数据
            save_dir: 保存目录
            filename: 文件名（不含扩展名），默认使用时间戳
        
        Returns:
            str: 保存的文件路径，失败返回None
        """
        if frame is None:
            print("错误: 无效的图像帧")
            return None
        
        # 确保保存目录存在
        os.makedirs(save_dir, exist_ok=True)
        
        # 生成文件名
        if filename is None:
            timestamp = datetime.now().strftime("%Y%m%d_%H%M%S_%f")[:-3]
            filename = f"screenshot_{timestamp}"
        
        filepath = os.path.join(save_dir, f"{filename}.jpg")
        
        # 保存图片
        success = cv2.imwrite(filepath, frame, [cv2.IMWRITE_JPEG_QUALITY, 95])
        if success:
            print(f"截图已保存: {filepath}")
            return filepath
        else:
            print(f"错误: 保存截图失败")
            return None
    
    def capture_and_save(self, save_dir="screenshots", filename=None):
        """
        捕获并保存截图（便捷方法）
        
        Args:
            save_dir: 保存目录
            filename: 文件名（不含扩展名）
        
        Returns:
            tuple: (图像帧, 文件路径)
        """
        frame = self.capture_frame()
        filepath = self.save_screenshot(frame, save_dir, filename)
        return frame, filepath


def list_video_devices(max_devices=10):
    """
    列出可用的视频设备
    
    Args:
        max_devices: 最大检测设备数量
    
    Returns:
        list: 可用设备索引列表
    """
    available = []
    for i in range(max_devices):
        cap = cv2.VideoCapture(i)
        if cap.isOpened():
            width = int(cap.get(cv2.CAP_PROP_FRAME_WIDTH))
            height = int(cap.get(cv2.CAP_PROP_FRAME_HEIGHT))
            print(f"设备 {i}: {width}x{height}")
            available.append(i)
            cap.release()
    return available


def quick_screenshot(device_index=0, save_dir="screenshots", filename=None):
    """
    快速截图函数（一次性调用）
    
    Args:
        device_index: 视频设备索引
        save_dir: 保存目录
        filename: 文件名
    
    Returns:
        tuple: (图像帧, 文件路径)
    """
    vc = VideoCapture(device_index)
    try:
        vc.connect()
        return vc.capture_and_save(save_dir, filename)
    finally:
        vc.disconnect()


# 主程序入口
if __name__ == "__main__":
    print("=== USB采集卡截图工具 ===\n")
    
    # 列出可用设备
    print("正在检测视频设备...")
    devices = list_video_devices()
    
    if not devices:
        print("未检测到视频设备!")
        exit(1)
    
    print(f"\n检测到 {len(devices)} 个视频设备: {devices}")
    
    # 使用第一个可用设备进行截图
    device_index = devices[0]
    print(f"\n使用设备 {device_index} 进行截图...")
    
    frame, filepath = quick_screenshot(device_index)
    
    if filepath:
        print(f"\n截图完成! 文件保存在: {filepath}")
    else:
        print("\n截图失败!")
