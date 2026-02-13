#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""
R3 Desk Controller - 远程键鼠控制脚本
功能：通过USB向Leonardo板1发送键盘/鼠标命令
用于双机远程控制系统
"""

import serial
import serial.tools.list_ports
import time
import platform
from typing import Optional


class R3DeskController:
    """R3远程桌面控制器"""
    
    def __init__(self, port: str = None, baudrate: int = 9600):
        """
        初始化控制器
        
        Args:
            port: 串口端口，None则自动检测
            baudrate: 波特率
        """
        self.port = port
        self.baudrate = baudrate
        self.serial_conn: Optional[serial.Serial] = None
        self.is_connected = False
        
        # 自动检测端口
        if self.port is None:
            self.port = self._auto_detect_port()
            if self.port:
                print(f"自动检测到设备: {self.port}")
            else:
                print("未检测到可用串口设备")
    
    def _auto_detect_port(self) -> Optional[str]:
        """自动检测Arduino串口"""
        try:
            ports = list(serial.tools.list_ports.comports())
            if not ports:
                return None
            
            print("检测到的串口设备:")
            for i, port in enumerate(ports, 1):
                print(f"  {i}. {port.device} - {port.description}")
            
            # 优先选择Arduino设备
            system = platform.system()
            arduino_patterns = ["usbserial", "usbmodem", "Arduino", "CH340", "CP210x"]
            
            for port in ports:
                desc = port.description.lower()
                for pattern in arduino_patterns:
                    if pattern.lower() in desc:
                        return port.device
            
            # 返回第一个设备
            return ports[0].device if ports else None
            
        except Exception as e:
            print(f"检测串口失败: {e}")
            return None
    
    def connect(self) -> bool:
        """连接到Arduino"""
        if not self.port:
            print("✗ 未指定串口")
            return False
        
        try:
            self.serial_conn = serial.Serial(self.port, self.baudrate, timeout=1)
            time.sleep(2)  # 等待Arduino重启
            
            # 清空缓冲区
            self.serial_conn.flushInput()
            self.serial_conn.flushOutput()
            
            self.is_connected = True
            print(f"✓ 已连接到 {self.port}")
            
            # 读取Arduino启动信息
            time.sleep(0.5)
            while self.serial_conn.in_waiting > 0:
                line = self.serial_conn.readline().decode('utf-8', errors='ignore').strip()
                if line:
                    print(f"  Arduino: {line}")
            
            return True
            
        except Exception as e:
            print(f"✗ 连接失败: {e}")
            return False
    
    def disconnect(self):
        """断开连接"""
        if self.serial_conn and self.serial_conn.is_open:
            self.serial_conn.close()
        self.is_connected = False
        print("✓ 已断开连接")
    
    def send_command(self, command: str) -> bool:
        """
        发送原始命令
        
        Args:
            command: 命令字符串
            
        Returns:
            bool: 发送成功返回True
        """
        if not self.is_connected or not self.serial_conn:
            print("✗ 未连接")
            return False
        
        try:
            self.serial_conn.flushInput()
            cmd = command + '\n'
            self.serial_conn.write(cmd.encode('utf-8'))
            print(f"TX: {command}")
            
            # 等待响应
            time.sleep(0.1)
            while self.serial_conn.in_waiting > 0:
                resp = self.serial_conn.readline().decode('utf-8', errors='ignore').strip()
                if resp:
                    print(f"RX: {resp}")
            
            return True
            
        except Exception as e:
            print(f"✗ 发送失败: {e}")
            return False
    
    # ==================== 键盘控制 ====================
    
    def send_key(self, key_name: str) -> bool:
        """
        发送按键
        
        Args:
            key_name: 按键名（如 A, DEL, ENTER, F1）
        """
        return self.send_command(f"KEY:{key_name.upper()}")
    
    def send_key_hold(self, key_name: str, hold_ms: int) -> bool:
        """
        发送长按按键
        
        Args:
            key_name: 按键名
            hold_ms: 按住时间（毫秒）
        """
        return self.send_command(f"KEYHOLD:{key_name.upper()}:{hold_ms}")
    
    def send_keys(self, key_names: list, delay_ms: int = 100) -> bool:
        """
        连续发送多个按键
        
        Args:
            key_names: 按键列表
            delay_ms: 按键间隔
        """
        for key in key_names:
            if not self.send_key(key):
                return False
            time.sleep(delay_ms / 1000.0)
        return True
    
    def type_text(self, text: str, delay_ms: int = 50) -> bool:
        """
        输入文本
        
        Args:
            text: 要输入的文本
            delay_ms: 字符间隔
        """
        for char in text:
            if char == ' ':
                self.send_key('SPACE')
            elif char == '\n':
                self.send_key('ENTER')
            elif char == '\t':
                self.send_key('TAB')
            else:
                self.send_key(char)
            time.sleep(delay_ms / 1000.0)
        return True
    
    # ==================== 鼠标控制 ====================
    
    def mouse_move(self, x: int, y: int) -> bool:
        """
        相对移动鼠标
        
        Args:
            x: X方向移动量（-127到127）
            y: Y方向移动量（-127到127）
        """
        return self.send_command(f"MOUSE:MOVE:{x}:{y}")
    
    def mouse_click(self, button: str = 'LEFT') -> bool:
        """
        鼠标点击
        
        Args:
            button: 按钮（LEFT/RIGHT/MIDDLE）
        """
        return self.send_command(f"MOUSE:CLICK:{button.upper()}")
    
    def mouse_move_click(self, x: int, y: int, button: str = 'LEFT') -> bool:
        """
        移动并点击
        
        Args:
            x: X移动量
            y: Y移动量
            button: 按钮
        """
        return self.send_command(f"MOUSE:MOVECLICK:{x}:{y}:{button.upper()}")
    
    def mouse_scroll(self, amount: int) -> bool:
        """
        滚轮滚动
        
        Args:
            amount: 滚动量（正数向上，负数向下）
        """
        return self.send_command(f"MOUSE:SCROLL:{amount}")
    
    def mouse_move_large(self, delta_x: int, delta_y: int, step: int = 100) -> bool:
        """
        大距离移动鼠标（分步）
        
        Args:
            delta_x: X总移动量
            delta_y: Y总移动量
            step: 每步最大移动量
        """
        remaining_x = delta_x
        remaining_y = delta_y
        
        while abs(remaining_x) > 5 or abs(remaining_y) > 5:
            move_x = max(-step, min(step, remaining_x))
            move_y = max(-step, min(step, remaining_y))
            
            if not self.mouse_move(move_x, move_y):
                return False
            
            remaining_x -= move_x
            remaining_y -= move_y
            time.sleep(0.02)
        
        return True


def print_menu():
    """打印菜单"""
    print("\n" + "=" * 50)
    print("       R3 Desk Controller - 远程控制")
    print("=" * 50)
    print("1. 连接Arduino")
    print("2. 断开连接")
    print("3. 发送按键")
    print("4. 发送长按按键")
    print("5. 输入文本")
    print("6. 鼠标移动")
    print("7. 鼠标点击")
    print("8. 鼠标滚轮")
    print("9. 发送原始命令")
    print("0. 退出")
    print("=" * 50)


def main():
    """主函数"""
    controller = R3DeskController()
    
    print("R3 Desk Controller 启动")
    print("请确保Leonardo板1已连接并烧录固件")
    
    while True:
        print_menu()
        
        try:
            choice = input("\n请选择 (0-9): ").strip()
            
            if choice == '0':
                print("退出程序...")
                controller.disconnect()
                break
            
            elif choice == '1':
                # 连接
                ports = list(serial.tools.list_ports.comports())
                if ports:
                    for i, port in enumerate(ports, 1):
                        print(f"{i}. {port.device} - {port.description}")
                    
                    port_input = input("输入端口（留空自动检测）: ").strip()
                    if port_input:
                        controller.port = port_input
                    
                    controller.connect()
                else:
                    print("✗ 未检测到串口设备")
            
            elif choice == '2':
                controller.disconnect()
            
            elif choice == '3':
                if not controller.is_connected:
                    print("✗ 请先连接")
                    continue
                key = input("输入按键名（如A, DEL, ENTER, F1）: ").strip()
                if key:
                    controller.send_key(key)
            
            elif choice == '4':
                if not controller.is_connected:
                    print("✗ 请先连接")
                    continue
                key = input("输入按键名: ").strip()
                hold = input("按住时间(ms): ").strip()
                if key and hold:
                    controller.send_key_hold(key, int(hold))
            
            elif choice == '5':
                if not controller.is_connected:
                    print("✗ 请先连接")
                    continue
                text = input("输入文本: ")
                if text:
                    controller.type_text(text)
            
            elif choice == '6':
                if not controller.is_connected:
                    print("✗ 请先连接")
                    continue
                x = int(input("X移动量: ").strip() or "0")
                y = int(input("Y移动量: ").strip() or "0")
                controller.mouse_move(x, y)
            
            elif choice == '7':
                if not controller.is_connected:
                    print("✗ 请先连接")
                    continue
                btn = input("按钮(LEFT/RIGHT/MIDDLE, 默认LEFT): ").strip() or "LEFT"
                controller.mouse_click(btn)
            
            elif choice == '8':
                if not controller.is_connected:
                    print("✗ 请先连接")
                    continue
                amount = int(input("滚动量（正上负下）: ").strip() or "0")
                controller.mouse_scroll(amount)
            
            elif choice == '9':
                if not controller.is_connected:
                    print("✗ 请先连接")
                    continue
                cmd = input("输入命令: ").strip()
                if cmd:
                    controller.send_command(cmd)
            
            else:
                print("✗ 无效选择")
        
        except KeyboardInterrupt:
            print("\n程序中断")
            controller.disconnect()
            break
        except ValueError as e:
            print(f"✗ 输入错误: {e}")
        except Exception as e:
            print(f"✗ 错误: {e}")


if __name__ == "__main__":
    main()
