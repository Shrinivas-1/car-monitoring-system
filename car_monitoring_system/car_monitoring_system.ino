#include <Wire.h>
#include <LiquidCrystal_I2C.h>

// ======================================================
//                     MOTOR PINS
// ======================================================
#define IN1 14
#define IN2 4
#define IN3 18
#define IN4 19

#define ENA 25
#define ENB 26

#define PWM_FREQ 5000
#define PWM_RESOLUTION 8

// ======================================================
//                    MQ135 SENSOR (ANALOG)
// ======================================================
#define MQ135_AO 35

// ======================================================
//                    MPU6050
// ======================================================
#define MPU_ADDR 0x68
#define SDA_PIN 21
#define SCL_PIN 22

// ======================================================
//                  HALL SENSOR
// ======================================================
#define HALL_PIN 34

// ======================================================
//                    MAIN SWITCH
// ======================================================
#define SWITCH_PIN 33

// ======================================================
//                CRASH DETECTION SETTINGS
// ======================================================
#define CRASH_THRESHOLD 60000
#define MPU_READ_INTERVAL 180

// ======================================================
//              MQ135 ANALOG THRESHOLDS
// ======================================================
#define BLOW_THRESHOLD 400       
#define ALCOHOL_THRESHOLD 500    

// ======================================================
//                       LCD
// ======================================================
LiquidCrystal_I2C lcd(0x27, 16, 2);   // change to 0x3F if needed

// ======================================================
//                    CONTROL VARIABLES
// ======================================================
int speedValue = 120;
char command;
bool isMoving = false;

// Alcohol check
bool alcoholPassed = false;
bool alcoholLock = false;

// Crash lock
bool accidentLock = false;

// MPU variables
int16_t ax = 0, ay = 0, az = 0;
int16_t pax = 0, pay = 0, paz = 0;

bool mpuOK = false;
unsigned long lastMPURead = 0;

// ======================================================
//              HALL SENSOR SPEED VARIABLES
// ======================================================
volatile int pulseCount = 0;
volatile unsigned long lastPulseTime = 0;

unsigned long lastCalcTime = 0;

float rpm = 0;
float speedKmph = 0;

// BO wheel approx 6–8 cm → taking average 7 cm
float wheelDiameter_cm = 7.0;
int magnetsPerRevolution = 1;

// ======================================================
//                SYSTEM SWITCH VARIABLES
// ======================================================
bool systemStarted = false;

// ======================================================
//                  FUNCTION DECLARATIONS
// ======================================================
void forward();
void backward();
void left();
void right();
void stopMotors();
void setSpeed(int spd);
void applySpeed();

bool initMPU();
bool readMPU();
void checkCrash();

void IRAM_ATTR hallISR();

// Alcohol check function
bool performAlcoholCheck();

// LCD helper
void showSystemStart();
void showSpeedLCD(float speed);
void showAlcoholLCD();
void showCrashLCD();
void showReadyLCD();
void showSystemOffLCD();
void showBlowLCD();
void showPassLCD();
void showCheckingLCD();

// ======================================================
//                         SETUP
// ======================================================
void setup() {
  Serial.begin(115200);
  delay(1000);

  Serial.println();
  Serial.println("=== SYSTEM STARTING ===");

  // ---------------- MOTOR PINS ----------------
  pinMode(IN1, OUTPUT);
  pinMode(IN2, OUTPUT);
  pinMode(IN3, OUTPUT);
  pinMode(IN4, OUTPUT);

  // ---------------- PWM SETUP ----------------
  ledcAttach(ENA, PWM_FREQ, PWM_RESOLUTION);
  ledcAttach(ENB, PWM_FREQ, PWM_RESOLUTION);

  // ---------------- MQ135 SENSOR ----------------
  pinMode(MQ135_AO, INPUT);

  // Better ADC range for ESP32
  analogReadResolution(12);  // 0 to 4095

  // ---------------- HALL SENSOR ----------------
  pinMode(HALL_PIN, INPUT);
  attachInterrupt(digitalPinToInterrupt(HALL_PIN), hallISR, FALLING);

  // ---------------- SWITCH ----------------
  pinMode(SWITCH_PIN, INPUT_PULLUP);

  // ---------------- I2C + LCD ----------------
  Wire.begin(SDA_PIN, SCL_PIN);
  Wire.setClock(50000);
  Wire.setTimeOut(50);

  lcd.init();
  lcd.backlight();

  showSystemOffLCD();

  delay(100);

  // ---------------- MPU6050 ----------------
  Serial.println("Initializing MPU6050...");
  mpuOK = initMPU();

  if (mpuOK) {
    Serial.println("MPU6050 READY");
  } else {
    Serial.println("MPU6050 NOT FOUND / I2C ERROR");
  }

  stopMotors();

  Serial.println("=== WAITING FOR SWITCH ON ===");
}

// ======================================================
//                          LOOP
// ======================================================
void loop() {

  // ==================================================
  //               0. MAIN SWITCH CONTROL
  // ==================================================
  bool switchOn = (digitalRead(SWITCH_PIN) == LOW);

  if (!switchOn) {
    stopMotors();
    systemStarted = false;
    alcoholPassed = false;
    alcoholLock = false;
    accidentLock = false;
    showSystemOffLCD();
    delay(200);
    return;
  }

  // ==================================================
  //      1. WHEN SWITCH TURNS ON -> ALCOHOL CHECK
  // ==================================================
  if (switchOn && !systemStarted) {
    Serial.println("=== SYSTEM TURNED ON ===");
    showSystemStart();

    bool cleanBreath = performAlcoholCheck();

    if (!cleanBreath) {
      alcoholLock = true;
      stopMotors();
      showAlcoholLCD();
      Serial.println("Vehicle Locked Due to Alcohol");
      systemStarted = false;
      delay(200);
      return;
    } else {
      alcoholPassed = true;
      alcoholLock = false;
      systemStarted = true;
      showPassLCD();
      showReadyLCD();
      Serial.println("Alcohol Check Passed");
      Serial.println("System Ready");
    }
  }

  // ==================================================
  //       2. IF ALCOHOL LOCKED, KEEP VEHICLE OFF
  // ==================================================
  if (alcoholLock) {
    stopMotors();
    showAlcoholLCD();
    delay(200);
    return;
  }

  // ==================================================
  //               3. CRASH DETECTION ONLY
  // ==================================================
  if (mpuOK && !accidentLock) {
    if (millis() - lastMPURead >= MPU_READ_INTERVAL) {
      lastMPURead = millis();

      if (readMPU()) {
        checkCrash();
      }
    }
  }

  // If crash detected -> vehicle remains locked
  if (accidentLock) {
    stopMotors();
    showCrashLCD();
    delay(200);
    return;
  }

  // ==================================================
  //               4. SERIAL MOTOR CONTROL
  // ==================================================
  if (Serial.available()) {
    command = Serial.read();

    switch (command) {
      case 'F': forward(); break;
      case 'B': backward(); break;
      case 'L': left(); break;
      case 'R': right(); break;
      case 'S': stopMotors(); Serial.println("Stop"); break;

      case '1': setSpeed(60); break;
      case '2': setSpeed(100); break;
      case '3': setSpeed(160); break;
    }
  }

  // ==================================================
  //               5. HALL SENSOR SPEED CHECK
  // ==================================================
  unsigned long currentTime = millis();

  if (currentTime - lastCalcTime >= 1000) {
    noInterrupts();
    int count = pulseCount;
    pulseCount = 0;
    interrupts();

    rpm = (count * 60.0) / magnetsPerRevolution;

    float circumference = 3.1416 * (wheelDiameter_cm / 100.0);
    float speed_mps = (count * circumference) / magnetsPerRevolution;
    speedKmph = speed_mps * 3.6;

    Serial.print("Pulse Count: ");
    Serial.print(count);
    Serial.print(" | RPM: ");
    Serial.print(rpm);
    Serial.print(" | Speed: ");
    Serial.print(speedKmph);
    Serial.println(" km/h");

    showSpeedLCD(speedKmph);

    lastCalcTime = currentTime;
  }

  delay(50);
}

// ======================================================
//              MQ135 ALCOHOL CHECK FUNCTION
// ======================================================
bool performAlcoholCheck() {
  showBlowLCD();
  Serial.println("Blow for Alcohol Check...");
  delay(1000);

  showCheckingLCD();
  Serial.println("Sampling breath for 2 seconds...");

  unsigned long startTime = millis();
  int maxValue = 0;

  while (millis() - startTime < 2000) {
    int mqValue = analogRead(MQ135_AO);

    if (mqValue > maxValue) {
      maxValue = mqValue;
    }

    Serial.print("MQ135 Analog Value: ");
    Serial.println(mqValue);

    delay(50);
  }

  Serial.println("==================================");
  Serial.print("MAX MQ135 VALUE: ");
  Serial.println(maxValue);
  Serial.println("==================================");

  // Step 1: Check if user actually blew
  if (maxValue < BLOW_THRESHOLD) {
    Serial.println("No strong breath detected -> Assuming clean breath");
    return true;
  }

  // Step 2: Check alcohol level
  if (maxValue >= ALCOHOL_THRESHOLD) {
    Serial.println("Alcohol Detected!");
    return false;   // NOT clean breath
  } else {
    Serial.println("Clean Breath Detected");
    return true;    // Clean breath
  }
}

// ======================================================
//                  HALL SENSOR INTERRUPT
// ======================================================
void IRAM_ATTR hallISR() {
  unsigned long now = millis();

  if (now - lastPulseTime > 50) {
    pulseCount++;
    lastPulseTime = now;
  }
}

// ======================================================
//                    MPU6050 FUNCTIONS
// ======================================================
bool initMPU() {
  Wire.beginTransmission(MPU_ADDR);
  Wire.write(0x6B);
  Wire.write(0x00);
  if (Wire.endTransmission(true) != 0) return false;
  delay(100);

  return true;
}

bool readMPU() {
  uint8_t buffer[14];

  Wire.beginTransmission(MPU_ADDR);
  Wire.write(0x3B);

  if (Wire.endTransmission(false) != 0) {
    return false;
  }

  int bytesReceived = Wire.requestFrom(MPU_ADDR, 14, true);

  if (bytesReceived != 14) {
    return false;
  }

  for (int i = 0; i < 14; i++) {
    if (Wire.available()) {
      buffer[i] = Wire.read();
    } else {
      return false;
    }
  }

  ax = (int16_t)(buffer[0] << 8 | buffer[1]);
  ay = (int16_t)(buffer[2] << 8 | buffer[3]);
  az = (int16_t)(buffer[4] << 8 | buffer[5]);

  return true;
}

void checkCrash() {
  long shockValue = 0;

  shockValue += abs(ax - pax);
  shockValue += abs(ay - pay);
  shockValue += abs(az - paz);

  if (shockValue > CRASH_THRESHOLD) {
    Serial.println("==================================");
    Serial.println("CRASH DETECTED");
    Serial.println("MOTOR STOPPED");
    Serial.println("MPU STATUS:");

    Serial.print("ACC: ");
    Serial.print(ax); Serial.print(" ");
    Serial.print(ay); Serial.print(" ");
    Serial.println(az);

    Serial.print("SHOCK VALUE: ");
    Serial.println(shockValue);

    Serial.println("==================================");

    stopMotors();
    accidentLock = true;
    showCrashLCD();
  }

  pax = ax;
  pay = ay;
  paz = az;
}

// ======================================================
//                    MOTOR FUNCTIONS
// ======================================================
void forward() {
  if (accidentLock || alcoholLock) return;

  isMoving = true;

  digitalWrite(IN1, HIGH);
  digitalWrite(IN2, LOW);
  digitalWrite(IN3, HIGH);
  digitalWrite(IN4, LOW);
  applySpeed();

  Serial.println("Forward");
}

void backward() {
  if (accidentLock || alcoholLock) return;

  isMoving = true;

  digitalWrite(IN1, LOW);
  digitalWrite(IN2, HIGH);
  digitalWrite(IN3, LOW);
  digitalWrite(IN4, HIGH);
  applySpeed();

  Serial.println("Backward");
}

void left() {
  if (accidentLock || alcoholLock) return;

  isMoving = true;

  digitalWrite(IN1, LOW);
  digitalWrite(IN2, HIGH);
  digitalWrite(IN3, HIGH);
  digitalWrite(IN4, LOW);
  applySpeed();

  Serial.println("Left");
}

void right() {
  if (accidentLock || alcoholLock) return;

  isMoving = true;

  digitalWrite(IN1, HIGH);
  digitalWrite(IN2, LOW);
  digitalWrite(IN3, LOW);
  digitalWrite(IN4, HIGH);
  applySpeed();

  Serial.println("Right");
}

void stopMotors() {
  isMoving = false;

  digitalWrite(IN1, LOW);
  digitalWrite(IN2, LOW);
  digitalWrite(IN3, LOW);
  digitalWrite(IN4, LOW);

  ledcWrite(ENA, 0);
  ledcWrite(ENB, 0);
}

// ======================================================
//                    SPEED CONTROL
// ======================================================
void setSpeed(int spd) {
  if (accidentLock || alcoholLock) return;

  speedValue = spd;
  applySpeed();

  Serial.print("Speed: ");
  Serial.println(spd);
}

void applySpeed() {
  ledcWrite(ENA, speedValue);
  ledcWrite(ENB, speedValue);
}

// ======================================================
//                    LCD FUNCTIONS
// ======================================================
void showSystemStart() {
  lcd.clear();
  lcd.setCursor(0, 0);
  lcd.print("System Starting");
  lcd.setCursor(0, 1);
  lcd.print("Please Wait...");
  delay(2000);
}

void showReadyLCD() {
  lcd.clear();
  lcd.setCursor(0, 0);
  lcd.print("System Ready");
  lcd.setCursor(0, 1);
  lcd.print("Speed: 0 km/h");
}

void showSpeedLCD(float speed) {
  lcd.clear();
  lcd.setCursor(0, 0);
  lcd.print("Vehicle Speed:");

  lcd.setCursor(0, 1);
  lcd.print(speed, 2);
  lcd.print(" km/h");
}

void showAlcoholLCD() {
  lcd.clear();
  lcd.setCursor(0, 0);
  lcd.print("Alcohol Found!");
  lcd.setCursor(0, 1);
  lcd.print("Vehicle Locked");
}

void showCrashLCD() {
  lcd.clear();
  lcd.setCursor(0, 0);
  lcd.print("Crash Detected");
  lcd.setCursor(0, 1);
  lcd.print("Motor Stopped");
}

void showSystemOffLCD() {
  lcd.clear();
  lcd.setCursor(0, 0);
  lcd.print("System OFF");
  lcd.setCursor(0, 1);
  lcd.print("Turn Switch ON");
}

void showBlowLCD() {
  lcd.clear();
  lcd.setCursor(0, 0);
  lcd.print("Blow for");
  lcd.setCursor(0, 1);
  lcd.print("Alcohol Check");
}

void showCheckingLCD() {
  lcd.clear();
  lcd.setCursor(0, 0);
  lcd.print("Checking...");
  lcd.setCursor(0, 1);
  lcd.print("Please Blow");
}

void showPassLCD() {
  lcd.clear();
  lcd.setCursor(0, 0);
  lcd.print("Alcohol Check");
  lcd.setCursor(0, 1);
  lcd.print("Passed");
  delay(1500);
}
