// ============================================================
// dev2_rom_getMsg.ino
// Leonardo板2固件 - UART接收 + USB HID执行
// 功能：从UART接收协议帧，解析后执行键盘/鼠标HID命令
// ============================================================

#include <Keyboard.h>
#include <Mouse.h>

// 协议常量
const byte FRAME_HEAD = 0xAA;
const byte FRAME_TAIL = 0x55;
const long UART_BAUD = 9600;

// 接收状态机
enum RxState {
  WAIT_HEAD,
  WAIT_LEN_H,
  WAIT_LEN_L,
  WAIT_DATA,
  WAIT_CHECKSUM,
  WAIT_TAIL
};

RxState rxState = WAIT_HEAD;
byte rxBuffer[256];
int rxLength = 0;
int rxIndex = 0;
byte rxChecksum = 0;
byte calculatedChecksum = 0;

// 按键延迟
const int KEY_PRESS_DELAY = 50;

void setup() {
  // 延迟启动
  delay(3000);
  
  // 初始化USB串口（调试用）
  Serial.begin(9600);
  
  // 初始化硬件UART（与板1通信）
  Serial1.begin(UART_BAUD);
  
  // 清空缓冲区
  while (Serial1.available() > 0) {
    Serial1.read();
  }
  
  // 初始化键盘和鼠标HID
  Keyboard.begin();
  Mouse.begin();
  
  // 初始化LED
  pinMode(LED_BUILTIN, OUTPUT);
  digitalWrite(LED_BUILTIN, LOW);
  
  // 发送启动信息
  Serial.println("=================================");
  Serial.println("Dev2 - UART to HID Bridge Ready!");
  Serial.println("UART Baud: 9600");
  Serial.println("Keyboard & Mouse HID enabled");
  Serial.println("=================================");
  
  // 启动指示灯
  for (int i = 0; i < 5; i++) {
    digitalWrite(LED_BUILTIN, HIGH);
    delay(100);
    digitalWrite(LED_BUILTIN, LOW);
    delay(100);
  }
}

void loop() {
  // 从UART接收数据
  while (Serial1.available() > 0) {
    byte b = Serial1.read();
    processReceivedByte(b);
  }
}

// 状态机处理接收的字节
void processReceivedByte(byte b) {
  switch (rxState) {
    case WAIT_HEAD:
      if (b == FRAME_HEAD) {
        rxState = WAIT_LEN_H;
        calculatedChecksum = 0;
      }
      break;
      
    case WAIT_LEN_H:
      rxLength = b << 8;
      rxState = WAIT_LEN_L;
      break;
      
    case WAIT_LEN_L:
      rxLength |= b;
      if (rxLength > 0 && rxLength <= 255) {
        rxIndex = 0;
        rxState = WAIT_DATA;
      } else {
        // 长度无效，重置
        rxState = WAIT_HEAD;
        Serial.println("ERROR:INVALID_LENGTH");
      }
      break;
      
    case WAIT_DATA:
      rxBuffer[rxIndex++] = b;
      calculatedChecksum ^= b;
      if (rxIndex >= rxLength) {
        rxState = WAIT_CHECKSUM;
      }
      break;
      
    case WAIT_CHECKSUM:
      rxChecksum = b;
      rxState = WAIT_TAIL;
      break;
      
    case WAIT_TAIL:
      if (b == FRAME_TAIL) {
        // 验证校验和
        if (rxChecksum == calculatedChecksum) {
          // 解析并执行命令
          rxBuffer[rxLength] = '\0';
          String command = String((char*)rxBuffer);
          
          Serial.print("UART RX OK: ");
          Serial.println(command);
          
          // LED指示接收成功
          digitalWrite(LED_BUILTIN, HIGH);
          
          // 处理命令
          processCommand(command);
          
          digitalWrite(LED_BUILTIN, LOW);
        } else {
          Serial.print("ERROR:CHECKSUM_MISMATCH expected=0x");
          Serial.print(calculatedChecksum, HEX);
          Serial.print(" got=0x");
          Serial.println(rxChecksum, HEX);
        }
      } else {
        Serial.println("ERROR:INVALID_TAIL");
      }
      // 重置状态机
      rxState = WAIT_HEAD;
      break;
  }
}

// 处理命令
void processCommand(String command) {
  command.trim();
  command.toUpperCase();
  
  if (command.length() == 0) {
    return;
  }
  
  Serial.println("Processing: " + command);
  
  if (command.startsWith("KEY:")) {
    String keyName = command.substring(4);
    processKeyCommand(keyName);
  } else if (command.startsWith("KEYHOLD:")) {
    String rest = command.substring(8);
    processKeyHoldCommand(rest);
  } else if (command.startsWith("MOUSE:")) {
    String mouseCmd = command.substring(6);
    processMouseCommand(mouseCmd);
  } else {
    Serial.println("ERROR:UNKNOWN_COMMAND:" + command);
  }
}

// 处理长按按键命令
void processKeyHoldCommand(String rest) {
  int idx = rest.indexOf(":");
  if (idx <= 0) {
    Serial.println("ERROR:INVALID_KEYHOLD_FORMAT");
    return;
  }
  
  String keyName = rest.substring(0, idx);
  String holdStr = rest.substring(idx + 1);
  int holdMs = holdStr.toInt();
  
  if (holdMs <= 0) {
    Serial.println("ERROR:INVALID_HOLD_TIME:" + holdStr);
    return;
  }
  
  int keyCode = getKeyCode(keyName);
  if (keyCode == -1) {
    Serial.println("ERROR:UNKNOWN_KEY:" + keyName);
    return;
  }
  
  Serial.println("Key hold: " + keyName + ", " + String(holdMs) + "ms");
  
  if (keyCode == 0) {
    char keyChar = getKeyChar(keyName);
    if (keyChar != 0) {
      Keyboard.press(keyChar);
      delay(holdMs);
      Keyboard.release(keyChar);
    }
  } else {
    Keyboard.press(keyCode);
    delay(holdMs);
    Keyboard.release(keyCode);
  }
  
  Serial.println("OK:KEYHOLD");
}

// 处理按键命令
void processKeyCommand(String keyName) {
  Serial.println("Processing key: " + keyName);
  
  int keyCode = getKeyCode(keyName);
  
  if (keyCode == -1) {
    Serial.println("ERROR:UNKNOWN_KEY:" + keyName);
    return;
  }
  
  if (keyCode == 0) {
    char keyChar = getKeyChar(keyName);
    if (keyChar != 0) {
      executeKeyPress(keyChar);
      Serial.println("OK:KEY:" + keyName);
    } else {
      Serial.println("ERROR:INVALID_KEY:" + keyName);
    }
  } else {
    executeKeyPress(keyCode);
    Serial.println("OK:KEY:" + keyName);
  }
}

// 处理鼠标命令
void processMouseCommand(String mouseCmd) {
  mouseCmd.trim();
  Serial.println("Processing mouse: " + mouseCmd);
  
  if (mouseCmd.startsWith("MOVECLICK:")) {
    // 格式：MOVECLICK:X:Y:BUTTON
    int idx1 = mouseCmd.indexOf(":");
    int idx2 = mouseCmd.indexOf(":", idx1 + 1);
    int idx3 = mouseCmd.indexOf(":", idx2 + 1);
    
    if (idx1 > 0 && idx2 > idx1 && idx3 > idx2) {
      int x = mouseCmd.substring(idx1 + 1, idx2).toInt();
      int y = mouseCmd.substring(idx2 + 1, idx3).toInt();
      String btn = mouseCmd.substring(idx3 + 1);
      
      Mouse.move(x, y);
      delay(50);
      mouseClickByName(btn);
      Serial.println("OK:MOUSE:MOVECLICK");
    } else {
      Serial.println("ERROR:INVALID_MOVECLICK_FORMAT");
    }
  }
  else if (mouseCmd.startsWith("MOVE:")) {
    // 格式：MOVE:X:Y
    int idx1 = mouseCmd.indexOf(":");
    int idx2 = mouseCmd.indexOf(":", idx1 + 1);
    
    if (idx1 > 0 && idx2 > idx1) {
      int x = mouseCmd.substring(idx1 + 1, idx2).toInt();
      int y = mouseCmd.substring(idx2 + 1).toInt();
      
      Mouse.move(x, y);
      Serial.println("OK:MOUSE:MOVE");
    } else {
      Serial.println("ERROR:INVALID_MOVE_FORMAT");
    }
  }
  else if (mouseCmd.startsWith("CLICK:")) {
    // 格式：CLICK:BUTTON
    String btn = mouseCmd.substring(6);
    mouseClickByName(btn);
    Serial.println("OK:MOUSE:CLICK");
  }
  else if (mouseCmd.startsWith("SCROLL:")) {
    // 格式：SCROLL:AMOUNT
    int amount = mouseCmd.substring(7).toInt();
    Mouse.move(0, 0, amount);
    Serial.println("OK:MOUSE:SCROLL");
  }
  else {
    Serial.println("ERROR:UNKNOWN_MOUSE_CMD:" + mouseCmd);
  }
}

// 鼠标点击
void mouseClickByName(String btn) {
  btn.trim();
  btn.toUpperCase();
  
  if (btn == "LEFT") {
    Mouse.click(MOUSE_LEFT);
  } else if (btn == "RIGHT") {
    Mouse.click(MOUSE_RIGHT);
  } else if (btn == "MIDDLE") {
    Mouse.click(MOUSE_MIDDLE);
  } else {
    Serial.println("ERROR:UNKNOWN_BUTTON:" + btn);
  }
}

// 执行按键（特殊键）
void executeKeyPress(int key) {
  Keyboard.press(key);
  delay(KEY_PRESS_DELAY);
  Keyboard.release(key);
  delay(10);
}

// 执行按键（字符）
void executeKeyPress(char key) {
  Keyboard.press(key);
  delay(KEY_PRESS_DELAY);
  Keyboard.release(key);
  delay(10);
}

// 获取按键代码
int getKeyCode(String keyName) {
  if (keyName == "DEL" || keyName == "DELETE") return KEY_DELETE;
  if (keyName == "ENTER" || keyName == "RETURN") return KEY_RETURN;
  if (keyName == "ESC" || keyName == "ESCAPE") return KEY_ESC;
  if (keyName == "TAB") return KEY_TAB;
  if (keyName == "SPACE") return ' ';
  if (keyName == "BACKSPACE") return KEY_BACKSPACE;
  
  // 箭头键
  if (keyName == "UP") return KEY_UP_ARROW;
  if (keyName == "DOWN") return KEY_DOWN_ARROW;
  if (keyName == "LEFT") return KEY_LEFT_ARROW;
  if (keyName == "RIGHT") return KEY_RIGHT_ARROW;
  
  // 功能键
  if (keyName == "F1") return KEY_F1;
  if (keyName == "F2") return KEY_F2;
  if (keyName == "F3") return KEY_F3;
  if (keyName == "F4") return KEY_F4;
  if (keyName == "F5") return KEY_F5;
  if (keyName == "F6") return KEY_F6;
  if (keyName == "F7") return KEY_F7;
  if (keyName == "F8") return KEY_F8;
  if (keyName == "F9") return KEY_F9;
  if (keyName == "F10") return KEY_F10;
  if (keyName == "F11") return KEY_F11;
  if (keyName == "F12") return KEY_F12;
  
  // 修饰键
  if (keyName == "CTRL") return KEY_LEFT_CTRL;
  if (keyName == "SHIFT") return KEY_LEFT_SHIFT;
  if (keyName == "ALT") return KEY_LEFT_ALT;
  if (keyName == "WIN" || keyName == "GUI") return KEY_LEFT_GUI;
  
  // 导航键
  if (keyName == "HOME") return KEY_HOME;
  if (keyName == "END") return KEY_END;
  if (keyName == "PAGEUP") return KEY_PAGE_UP;
  if (keyName == "PAGEDOWN") return KEY_PAGE_DOWN;
  if (keyName == "INSERT") return KEY_INSERT;
  
  // 单字符
  if (keyName.length() == 1) {
    return 0;
  }
  
  return -1;
}

// 获取字符按键
char getKeyChar(String keyName) {
  if (keyName.length() != 1) return 0;
  
  char c = keyName.charAt(0);
  
  // 字母转小写
  if (c >= 'A' && c <= 'Z') {
    return c + 32;
  }
  
  // 数字
  if (c >= '0' && c <= '9') {
    return c;
  }
  
  // 特殊字符
  switch (c) {
    case '!': case '@': case '#': case '$': case '%':
    case '^': case '&': case '*': case '(': case ')':
    case '-': case '_': case '=': case '+':
    case '[': case ']': case '{': case '}':
    case '\\': case '|': case ';': case ':':
    case '\'': case '"': case ',': case '.':
    case '<': case '>': case '/': case '?':
    case '`': case '~':
      return c;
    default:
      return 0;
  }
}
