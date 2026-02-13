// ============================================================
// dev1_rom_sendMsg.ino
// Leonardo板1固件 - USB接收 + UART转发
// 功能：从电脑通过USB接收键盘/鼠标命令，封装后通过UART发送到板2
// ============================================================

// 协议常量
const byte FRAME_HEAD = 0xAA;
const byte FRAME_TAIL = 0x55;
const long USB_BAUD = 9600;
const long UART_BAUD = 9600;

// 全局变量
String receivedCommand = "";
bool commandComplete = false;

void setup() {
  // 延迟启动，避免上传程序时的冲突
  delay(2000);
  
  // 初始化USB串口（与电脑通信）
  Serial.begin(USB_BAUD);
  
  // 初始化硬件UART（与板2通信）
  // Leonardo的Serial1使用 TX=Pin1, RX=Pin0
  Serial1.begin(UART_BAUD);
  
  // 清空串口缓冲区
  while (Serial.available() > 0) {
    Serial.read();
  }
  while (Serial1.available() > 0) {
    Serial1.read();
  }
  
  // 初始化LED指示灯
  pinMode(LED_BUILTIN, OUTPUT);
  digitalWrite(LED_BUILTIN, LOW);
  
  // 发送启动信息
  Serial.println("=================================");
  Serial.println("Dev1 - USB to UART Bridge Ready!");
  Serial.println("USB Baud: 9600, UART Baud: 9600");
  Serial.println("Waiting for commands...");
  Serial.println("=================================");
  
  // 启动指示灯闪烁
  for (int i = 0; i < 3; i++) {
    digitalWrite(LED_BUILTIN, HIGH);
    delay(150);
    digitalWrite(LED_BUILTIN, LOW);
    delay(150);
  }
}

// 计算校验和（异或所有字节）
byte calculateChecksum(const byte* data, int len) {
  byte checksum = 0;
  for (int i = 0; i < len; i++) {
    checksum ^= data[i];
  }
  return checksum;
}

// 封装并通过UART发送命令
void sendToUART(String cmd) {
  int len = cmd.length();
  
  if (len == 0 || len > 255) {
    Serial.println("ERROR:INVALID_CMD_LENGTH");
    return;
  }
  
  // 构建数据帧
  // [0xAA] [长度高] [长度低] [数据...] [校验和] [0x55]
  
  // 发送帧头
  Serial1.write(FRAME_HEAD);
  
  // 发送长度（2字节，高位在前）
  Serial1.write((byte)(len >> 8));
  Serial1.write((byte)(len & 0xFF));
  
  // 发送数据并计算校验和
  byte checksum = 0;
  for (int i = 0; i < len; i++) {
    byte b = (byte)cmd.charAt(i);
    Serial1.write(b);
    checksum ^= b;
  }
  
  // 发送校验和
  Serial1.write(checksum);
  
  // 发送帧尾
  Serial1.write(FRAME_TAIL);
  
  // 调试输出
  Serial.print("UART TX: ");
  Serial.print(cmd);
  Serial.print(" [len=");
  Serial.print(len);
  Serial.print(", chk=0x");
  Serial.print(checksum, HEX);
  Serial.println("]");
  
  // LED指示发送
  digitalWrite(LED_BUILTIN, HIGH);
  delay(30);
  digitalWrite(LED_BUILTIN, LOW);
}

void loop() {
  // 从USB串口接收数据
  while (Serial.available() > 0) {
    char inChar = (char)Serial.read();
    
    // 检查命令结束符
    if (inChar == '\n' || inChar == '\r') {
      if (receivedCommand.length() > 0) {
        commandComplete = true;
      }
    } else if (inChar >= 32 && inChar <= 126) {
      // 只接受可打印字符
      receivedCommand += inChar;
    }
  }
  
  // 处理完整的命令
  if (commandComplete) {
    // 清理命令
    receivedCommand.trim();
    
    if (receivedCommand.length() > 0) {
      Serial.print("USB RX: ");
      Serial.println(receivedCommand);
      
      // 转发到UART
      sendToUART(receivedCommand);
    }
    
    // 重置状态
    receivedCommand = "";
    commandComplete = false;
    
    // 清空剩余数据
    delay(10);
    while (Serial.available() > 0) {
      Serial.read();
    }
  }
  
  // 检查UART是否有返回数据（可选：板2的响应）
  while (Serial1.available() > 0) {
    char c = (char)Serial1.read();
    Serial.print(c);  // 透传板2的响应到USB
  }
}
