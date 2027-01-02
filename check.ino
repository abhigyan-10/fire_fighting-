// ==================== MOTOR PINS (Your ESP32 GPIO Mapping) ====================
// Left L298N Driver
#define L_EN  4   // ENA + ENB tied together (PWM)
#define L_IN1 25
#define L_IN2 26
#define L_IN3 27
#define L_IN4 14

// Right L298N Driver
#define R_EN  13  // ENA + ENB tied together (PWM)
#define R_IN1 18
#define R_IN2 19
#define R_IN3 21
#define R_IN4 22

// ==================== FLAME SENSOR PINS (Analog Out) ====================
#define LEFT_FLAME   32
#define CENTRE_FLAME 35
#define RIGHT_FLAME  34

// ==================== TUNING SETTINGS ====================
const int DRIVE_SPEED       = 110;   // Slow forward speed
const int TURN_SPEED        = 120;   // Zero-turn spin speed
const int FLAME_THRESHOLD   = 2800;  // Lower value = stronger flame (~3800–4095 no fire)
const int FLICKER_THRESHOLD = 150;   // Min (max - min) variation to confirm real flame vs sunlight
const int SAMPLE_COUNT      = 15;    // Readings per cycle (15 * 10 ms = 150 ms window)

void setup() {
  Serial.begin(115200);

  int pins[] = {
    L_EN, L_IN1, L_IN2, L_IN3, L_IN4,
    R_EN, R_IN1, R_IN2, R_IN3, R_IN4
  };
  for (int i = 0; i < 10; i++) {
    pinMode(pins[i], OUTPUT);
  }
  stopMotors();
}

// ---------- Low-Level Individual Motor Helper ----------
// dir: 1 = Forward, -1 = Reverse, 0 = Stop
void setMotor(int enPin, int inA, int inB, int dir, int speed) {
  if (dir == 1) {
    digitalWrite(inA, HIGH);
    digitalWrite(inB, LOW);
    analogWrite(enPin, speed);
  } else if (dir == -1) {
    digitalWrite(inA, LOW);
    digitalWrite(inB, HIGH);
    analogWrite(enPin, speed);
  } else {
    digitalWrite(inA, LOW);
    digitalWrite(inB, LOW);
    analogWrite(enPin, 0);
  }
}

void setLeftSide(int dir, int speed) {
  // Inverted (-dir) because your left motors were wired in reverse
  int actualDir = -dir;
  setMotor(L_EN, L_IN1, L_IN2, actualDir, speed);
  setMotor(L_EN, L_IN3, L_IN4, actualDir, speed);
}

void setRightSide(int dir, int speed) {
  setMotor(R_EN, R_IN1, R_IN2, dir, speed);
  setMotor(R_EN, R_IN3, R_IN4, dir, speed);
}

// ---------- Standard Zero-Turn Movement Functions ----------
void moveForward(int speed) {
  setLeftSide(1, speed);
  setRightSide(1, speed);
}

void moveBackward(int speed) {
  setLeftSide(-1, speed);
  setRightSide(-1, speed);
}

void turnRightZero(int speed) { // FL + RL Forward | FR + RR Reverse
  setLeftSide(1, speed);
  setRightSide(-1, speed);
}

void turnLeftZero(int speed) {  // FL + RL Reverse | FR + RR Forward
  setLeftSide(-1, speed);
  setRightSide(1, speed);
}

void stopMotors() {
  setLeftSide(0, 0);
  setRightSide(0, 0);
}

// ---------- Sunlight vs. Flame Flicker Sampling ----------
void readFlameSensors(int &lAvg, int &cAvg, int &rAvg,
                      int &lFlick, int &cFlick, int &rFlick) {
  int lMin = 4095, lMax = 0; long lSum = 0;
  int cMin = 4095, cMax = 0; long cSum = 0;
  int rMin = 4095, rMax = 0; long rSum = 0;

  for (int i = 0; i < SAMPLE_COUNT; i++) {
    int lv = analogRead(LEFT_FLAME);
    int cv = analogRead(CENTRE_FLAME);
    int rv = analogRead(RIGHT_FLAME);

    lSum += lv; if (lv < lMin) lMin = lv; if (lv > lMax) lMax = lv;
    cSum += cv; if (cv < cMin) cMin = cv; if (cv > cMax) cMax = cv;
    rSum += rv; if (rv < rMin) rMin = rv; if (rv > rMax) rMax = rv;

    delay(10);
  }

  lAvg = lSum / SAMPLE_COUNT; lFlick = lMax - lMin;
  cAvg = cSum / SAMPLE_COUNT; cFlick = cMax - cMin;
  rAvg = rSum / SAMPLE_COUNT; rFlick = rMax - rMin;
}

// ==================== MAIN LOOP ====================
void loop() {
  int lVal, cVal, rVal;
  int lFlick, cFlick, rFlick;

  readFlameSensors(lVal, cVal, rVal, lFlick, cFlick, rFlick);

  Serial.print("L: "); Serial.print(lVal); Serial.print(" (f:"); Serial.print(lFlick); Serial.print(")");
  Serial.print(" | C: "); Serial.print(cVal); Serial.print(" (f:"); Serial.print(cFlick); Serial.print(")");
  Serial.print(" | R: "); Serial.print(rVal); Serial.print(" (f:"); Serial.print(rFlick); Serial.print(")");

  // Must be below threshold AND flickering to count as a real flame
  bool lFire = (lVal < FLAME_THRESHOLD && lFlick > FLICKER_THRESHOLD);
  bool cFire = (cVal < FLAME_THRESHOLD && cFlick > FLICKER_THRESHOLD);
  bool rFire = (rVal < FLAME_THRESHOLD && rFlick > FLICKER_THRESHOLD);

  if (!lFire && !cFire && !rFire) {
    Serial.println("  --> No real flame. Stopped.");
    stopMotors();
  }
  else if (cVal <= lVal && cVal <= rVal) {
    Serial.println("  --> FIRE CENTRE! Moving Forward (Slow)");
    moveForward(DRIVE_SPEED);
  }
  else if (lVal < rVal) {
    Serial.println("  --> FIRE LEFT! Zero-Turn Left");
    turnLeftZero(TURN_SPEED);
  }
  else {
    Serial.println("  --> FIRE RIGHT! Zero-Turn Right");
    turnRightZero(TURN_SPEED);
  }

  delay(100);
}
