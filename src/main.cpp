#include <Arduino.h>
#include <Stepper.h>
#include <WiFi.h>

#define BLYNK_TEMPLATE_ID "TMPL6E1Q6PcRU"
#define BLYNK_TEMPLATE_NAME "WINDOW"
#define BLYNK_AUTH_TOKEN "OaQeJ5StG7hsurUNJUpPiRKx20XrH9jk"

#include <BlynkSimpleEsp32.h>

char ssid[] = "iPhoneHoat";
char pass[] = "12345678";

#define RAIN_SENSOR_PIN 4
#define GAS_SENSOR_PIN  5
#define LIMIT_SWITCH_PIN 32 

#define BUTTON_PIN      12
#define BUTTON_AUTOMODE_PIN 16
#define BUTTON_CONTROLMODE_PIN 14
#define BUTTON_OPEN_PIN  19
#define BUTTON_CLOSE_PIN 21

#define IN1 27
#define IN2 26
#define IN3 25
#define IN4 33
#define STEPS_PER_REV 2048
Stepper windowStepper(STEPS_PER_REV, IN1, IN3, IN2, IN4);
int currentDirection = 1;
unsigned long lastStepTime = 0;
const unsigned long stepInterval = 1;

#define LED_1 17
#define LED_2 18

int currentStepPos = 0;
const int MAX_STEPS = STEPS_PER_REV * 2.3;

bool motorState = 1;
bool buttonPressed = 0;
bool autoState = 1;
bool autoPressed = 0;
bool controlMode = 0;
bool controlPressed = 0;
bool gasOverride = false;
bool blynkOpenHold = false;
bool blynkCloseHold = false;
bool wifiConnected = false;


void setupPins() {
  pinMode(RAIN_SENSOR_PIN, INPUT);
  pinMode(GAS_SENSOR_PIN, INPUT);
  pinMode(LIMIT_SWITCH_PIN, INPUT_PULLUP);
  pinMode(BUTTON_PIN, INPUT_PULLUP);
  pinMode(BUTTON_AUTOMODE_PIN, INPUT_PULLUP);
  pinMode(BUTTON_CONTROLMODE_PIN, INPUT_PULLUP);
  pinMode(BUTTON_OPEN_PIN, INPUT_PULLUP);
  pinMode(BUTTON_CLOSE_PIN, INPUT_PULLUP);
  pinMode(LED_1, OUTPUT);
  pinMode(LED_2, OUTPUT);
  digitalWrite(LED_1, HIGH);
  digitalWrite(LED_2, LOW);
}

void performHoming() {
  Serial.println("Đang chạy về vị trí đóng để hiệu chuẩn...");
  while (digitalRead(LIMIT_SWITCH_PIN) == HIGH) {
    windowStepper.step(-1); 
    delay(stepInterval);
  }
  currentStepPos = 0;
  currentDirection = 0;
  motorState = 0;
  Serial.println("Đã chạm công tắc giới hạn. Vị trí = 0. Trạng thái = ĐÓNG");

  if (wifiConnected) {
    Blynk.virtualWrite(V0, motorState);
  }
}


void open() {
  if (currentStepPos < MAX_STEPS) {
    currentDirection = 1;
    motorState = 1;
    Serial.println("Mở cửa (Stepper)");
    if (wifiConnected) Blynk.virtualWrite(V0, 1);
  } else {
    currentDirection = 0;
  }
}

void close() {
  if (currentStepPos > 0) {
    currentDirection = -1;
    motorState = 0;
    Serial.println("Đóng cửa (Stepper)");
    if (wifiConnected) Blynk.virtualWrite(V0, 0);
  } else {
    currentDirection = 0;
  }
}

void handleRainSensor(int rainValue) {
  if (!gasOverride && rainValue == LOW && motorState == 1) {
    Serial.println("Mưa");
    if (wifiConnected) Blynk.logEvent("rain", "Phát hiện mưa!");
    close();
  }
}

void handleGasSensor(int gasValue) {
  if (gasValue == LOW && motorState == 0) {
    Serial.println("Phát hiện khí gas");
    if (wifiConnected) Blynk.logEvent("gas", "Phát hiện khí gas!");
    open();
    gasOverride = true;
  } else if (gasValue == HIGH) {
    gasOverride = false;
  }
}

void handleButton() {
  int buttonvalue = digitalRead(BUTTON_PIN);
  if (buttonvalue == LOW && buttonPressed == 0 && !gasOverride) {
    buttonPressed = 1;
    if (motorState == 0) open();
    else close();
  }
  if (buttonvalue == HIGH) buttonPressed = 0;
}

void handleAutoModeToggle() {
  int autoValue = digitalRead(BUTTON_AUTOMODE_PIN);
  if (autoValue == LOW && autoPressed == 0) {
    autoPressed = 1;
    autoState = !autoState;
    digitalWrite(LED_1, autoState ? HIGH : LOW);
    Serial.print("Chuyển chế độ: ");
    Serial.println(autoState ? "TỰ ĐỘNG" : "THỦ CÔNG");
    if (wifiConnected) Blynk.virtualWrite(V3, autoState);
  }
  if (autoValue == HIGH) autoPressed = 0;
}

void handleHoldButtons() {
  if (gasOverride) {
    currentDirection = 0;
    return;
  }

  bool openHold = digitalRead(BUTTON_OPEN_PIN) == LOW || blynkOpenHold;
  bool closeHold = digitalRead(BUTTON_CLOSE_PIN) == LOW || blynkCloseHold;

  if (openHold && currentStepPos < MAX_STEPS) {
    currentDirection = 1;
    motorState = 1;
  } else if (closeHold && currentStepPos > 0) {
    currentDirection = -1;
    motorState = 0;
  } else {
    currentDirection = 0;
  }
}

void handleControlModeToggle() {
  int ctrlValue = digitalRead(BUTTON_CONTROLMODE_PIN);
  if (ctrlValue == LOW && controlPressed == 0) {
    controlPressed = 1;
    controlMode = !controlMode;
    digitalWrite(LED_2, controlMode ? HIGH : LOW);
    Serial.print("Điều khiển bằng: ");
    Serial.println(controlMode ? "2 NÚT GIỮ" : "1 NÚT BẤM");
    if (wifiConnected) Blynk.virtualWrite(V4, controlMode);
  }
  if (ctrlValue == HIGH) controlPressed = 0;
}

BLYNK_WRITE(V0) {
  int val = param.asInt();
  if (!gasOverride) {
    if (val == 1) open();
    else close();
  }
}

BLYNK_WRITE(V1) {
  int val = param.asInt();
  blynkOpenHold = (val == 1);
  Serial.println(blynkOpenHold ? "Blynk giữ mở" : "Blynk thả mở");
}

BLYNK_WRITE(V2) {
  int val = param.asInt();
  blynkCloseHold = (val == 1);
  Serial.println(blynkCloseHold ? "Blynk giữ đóng" : "Blynk thả đóng");
}

BLYNK_WRITE(V3) {
  int val = param.asInt();
  autoState = val;
  digitalWrite(LED_1, autoState ? HIGH : LOW);
  Serial.print("Chuyển chế độ (từ Blynk): ");
  Serial.println(autoState ? "TỰ ĐỘNG" : "THỦ CÔNG");
}

BLYNK_WRITE(V4) {
  int val = param.asInt();
  controlMode = val;
  digitalWrite(LED_2, controlMode ? HIGH : LOW);
  Serial.print("Chuyển chế độ điều khiển (từ Blynk): ");
  Serial.println(controlMode ? "2 NÚT GIỮ" : "1 NÚT BẤM");
}

BLYNK_CONNECTED() {
  Blynk.virtualWrite(V0, motorState);
  Blynk.virtualWrite(V3, autoState);
  Blynk.virtualWrite(V4, controlMode);
  Blynk.virtualWrite(V1, blynkOpenHold);
  Blynk.virtualWrite(V2, blynkCloseHold);
}

void setup() {
  Serial.begin(9600);
  setupPins();
  windowStepper.setSpeed(17);
  Serial.println("Đang kết nối Wi-Fi...");

  WiFi.begin(ssid, pass);
  unsigned long startAttemptTime = millis();
  while (WiFi.status() != WL_CONNECTED && millis() - startAttemptTime < 15000) {
    delay(100);
    Serial.print(".");
  }

  if (WiFi.status() == WL_CONNECTED) {
    Serial.println("\nĐã kết nối Wi-Fi");
    wifiConnected = true;
    Blynk.config(BLYNK_AUTH_TOKEN);
    if (Blynk.connect(5000)) {
      Serial.println("Đã kết nối Blynk server");
    } else {
      Serial.println("Không thể kết nối Blynk server. Chạy chế độ OFFLINE.");
      wifiConnected = false;
    }
  } else {
    Serial.println("\nKhông thể kết nối Wi-Fi. Chế độ OFFLINE.");
    wifiConnected = false;
  }

  Serial.println("Hệ thống khởi động...");
  performHoming();

  if (wifiConnected) {
    Blynk.virtualWrite(V0, motorState);
    Blynk.virtualWrite(V3, autoState);
    Blynk.virtualWrite(V4, controlMode);
    Blynk.virtualWrite(V1, blynkOpenHold);
    Blynk.virtualWrite(V2, blynkCloseHold);
  }
}

void loop() {
  int rainValue = digitalRead(RAIN_SENSOR_PIN);
  int gasValue = digitalRead(GAS_SENSOR_PIN);

  handleGasSensor(gasValue);
  handleAutoModeToggle();
  handleControlModeToggle();

  if (autoState && rainValue == LOW) {
    handleRainSensor(rainValue);
  } else if (!gasOverride) {
    if (controlMode == 0) handleButton();
    else handleHoldButtons();
  }

  if (currentDirection != 0 && millis() - lastStepTime >= stepInterval) {
    lastStepTime = millis();
    if ((currentDirection == 1 && currentStepPos < MAX_STEPS) || (currentDirection == -1 && currentStepPos > 0)) {
      windowStepper.step(currentDirection);
      currentStepPos += currentDirection;
    } else {
      currentDirection = 0;
    }
  }

  if (wifiConnected) {
    Blynk.run();
  }

  yield();
}
