#include <Wire.h>
#include <LiquidCrystal_I2C.h>

LiquidCrystal_I2C lcd(0x27, 16, 2);

// Laser pins
const int LASER_PIN = 12;

// Sensor pins
const int SENSOR1_PIN = A0;
const int SENSOR2_PIN = A1;

// Baseline calibration
int sensor1Baseline = 0;
int sensor2Baseline = 0;
bool baselineCalibrated = false;

// Trigger threshold
const int TRIGGER_THRESHOLD = 150;

// Counters
int peopleInside = 0;
int totalEntered = 0;
int totalExited = 0;

// Sensor states
bool sensor1Blocked = false;
bool sensor2Blocked = false;

// Timing
unsigned long lastSensor1Time = 0;
unsigned long lastSensor2Time = 0;

// Debounce
const unsigned long DEBOUNCE_TIME = 300;
const unsigned long DIRECTION_TIMEOUT = 2000;

// Direction detection
bool sensor1TriggeredFirst = false;
bool sensor2TriggeredFirst = false;
unsigned long firstTriggerTime = 0;

void setup() {
  Serial.begin(9600);

  // Pin setup
  pinMode(LASER_PIN, OUTPUT);

  // LCD setup
  lcd.init();
  lcd.backlight();
  lcd.clear();

  lcd.setCursor(0, 0);
  lcd.print("Calibrating...");
  lcd.setCursor(0, 1);
  lcd.print("Do not block!");

  // Calibrate without lasers
  calibrateBaseline();

  // Turn on lasers AFTER calibration
  digitalWrite(LASER_PIN, HIGH);
  delay(1000);

  // Recalibrate with lasers
  calibrateBaselineWithLasers();

  lcd.clear();
  lcd.setCursor(0, 0);
  lcd.print("System Ready");
  lcd.setCursor(0, 1);
  lcd.print("Base:");
  lcd.print(sensor1Baseline);
  lcd.print(",");
  lcd.print(sensor2Baseline);

  Serial.println("=== Calibration Complete ===");
  Serial.print("Sensor1 Baseline: ");
  Serial.println(sensor1Baseline);
  Serial.print("Sensor2 Baseline: ");
  Serial.println(sensor2Baseline);
  Serial.println("Waiting for detection...");

  delay(2000);
}

void calibrateBaseline() {
  long sum1 = 0, sum2 = 0;
  int samples = 100;

  for (int i = 0; i < samples; i++) {
    sum1 += analogRead(SENSOR1_PIN);
    sum2 += analogRead(SENSOR2_PIN);
    delay(10);
  }

  sensor1Baseline = sum1 / samples;
  sensor2Baseline = sum2 / samples;
}

void calibrateBaselineWithLasers() {
  long sum1 = 0, sum2 = 0;
  int samples = 100;

  for (int i = 0; i < samples; i++) {
    sum1 += analogRead(SENSOR1_PIN);
    sum2 += analogRead(SENSOR2_PIN);
    delay(10);
  }

  sensor1Baseline = sum1 / samples;
  sensor2Baseline = sum2 / samples;
  baselineCalibrated = true;
}

void loop() {
  // Read sensor values
  int sensor1Value = analogRead(SENSOR1_PIN);
  int sensor2Value = analogRead(SENSOR2_PIN);

  // Calculate difference from baseline
  int sensor1Diff = sensor1Baseline - sensor1Value;
  int sensor2Diff = sensor2Baseline - sensor2Value;

  // Handle sensors
  handleSensor(sensor1Diff, 1, &sensor1Blocked, &lastSensor1Time);
  handleSensor(sensor2Diff, 2, &sensor2Blocked, &lastSensor2Time);

  // Check direction
  checkDirection();

  // Update display
  static unsigned long lastDisplayUpdate = 0;
  if (millis() - lastDisplayUpdate > 500) {
    updateDisplay(sensor1Value, sensor2Value, sensor1Diff, sensor2Diff);
    printDebugInfo(sensor1Value, sensor2Value, sensor1Diff, sensor2Diff);
    lastDisplayUpdate = millis();
  }

  // Auto baseline correction
  static unsigned long lastBaselineUpdate = 0;
  if (millis() - lastBaselineUpdate > 10000) {
    if (!sensor1Blocked && !sensor2Blocked) {
      sensor1Baseline = (sensor1Baseline * 9 + sensor1Value) / 10;
      sensor2Baseline = (sensor2Baseline * 9 + sensor2Value) / 10;
    }
    lastBaselineUpdate = millis();
  }

  delay(50);
}

void handleSensor(int sensorDiff, int sensorNum, bool* blocked, unsigned long* lastTime) {
  if (sensorDiff > TRIGGER_THRESHOLD && !(*blocked)) {
    if (millis() - *lastTime > DEBOUNCE_TIME) {
      *blocked = true;
      *lastTime = millis();

      if (!sensor1TriggeredFirst && !sensor2TriggeredFirst) {
        if (sensorNum == 1) {
          sensor1TriggeredFirst = true;
        } else {
          sensor2TriggeredFirst = true;
        }
        firstTriggerTime = millis();

        Serial.print("Sensor ");
        Serial.print(sensorNum);
        Serial.print(" triggered! Diff: ");
        Serial.println(sensorDiff);
      }

      blinkBacklight();
    }
  } else if (sensorDiff < (TRIGGER_THRESHOLD / 2) && *blocked) {
    *blocked = false;
  }
}

void checkDirection() {
  if (sensor1TriggeredFirst && sensor2Blocked) {
    if (millis() - firstTriggerTime < DIRECTION_TIMEOUT) {
      peopleInside++;
      totalEntered++;
      Serial.println(">>> ENTER! Inside:" + String(peopleInside));
    }
    resetDirectionFlags();
  } else if (sensor2TriggeredFirst && sensor1Blocked) {
    if (millis() - firstTriggerTime < DIRECTION_TIMEOUT && peopleInside > 0) {
      peopleInside--;
      totalExited++;
      Serial.println("<<< EXIT! Inside: " + String(peopleInside));
    }
    resetDirectionFlags();
  }

  if ((sensor1TriggeredFirst || sensor2TriggeredFirst) && (millis() - firstTriggerTime > DIRECTION_TIMEOUT)) {
    Serial.println("Direction timeout - reset");
    resetDirectionFlags();
  }
}

void resetDirectionFlags() {
  sensor1TriggeredFirst = false;
  sensor2TriggeredFirst = false;
  firstTriggerTime = 0;
}

void blinkBacklight() {
  lcd.noBacklight();
  delay(50);
  lcd.backlight();
}

void updateDisplay(int val1, int val2, int diff1, int diff2) {
  lcd.clear();

  // Line 1: Current status
  lcd.setCursor(0, 0);
  lcd.print("Inside:");
  lcd.setCursor(8, 0);
  lcd.print(peopleInside);

  // Line 2: Sensor info
  lcd.setCursor(0, 1);
  if (sensor1Blocked || sensor2Blocked) {
    lcd.print("BLOCKED");
  } else {
    lcd.print("READY");
  }

  lcd.setCursor(8, 1);
  lcd.print("D:");
  lcd.print(diff1);
  lcd.print(",");
  lcd.print(diff2);
}

void printDebugInfo(int val1, int val2, int diff1, int diff2) {
  Serial.print("S1:");
  Serial.print(val1);
  Serial.print("(");
  Serial.print(diff1);
  Serial.print(") S2:");
  Serial.print(val2);
  Serial.print("(");
  Serial.print(diff2);
  Serial.print(") | Inside:");
  Serial.print(peopleInside);
  Serial.print(" In:");
  Serial.print(totalEntered);
  Serial.print(" Out:");
  Serial.println(totalExited);
}

// Serial commands
void serialEvent() {
  if (Serial.available()) {
    String command = Serial.readStringUntil('\n');
    command.trim();

    if (command == "reset") {
      peopleInside = 0;
      totalEntered = 0;
      totalExited = 0;
      Serial.println("=== COUNTERS RESET ===");
    } else if (command == "calibrate") {
      calibrateBaselineWithLasers();
      Serial.println("=== RECALIBRATED ===");
    } else if (command == "help") {
      Serial.println("Commands: reset, calibrate, help");
    }
  }
}
