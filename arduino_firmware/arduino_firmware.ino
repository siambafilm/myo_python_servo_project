#include <Servo.h>
#include <EEPROM.h>

const int EMG_PIN = A0;
const int SERVO_PIN = 9;
const int LED_PIN = LED_BUILTIN;

const int ANGLE_MIN = 20;
const int ANGLE_MAX = 160;
const float SERVO_SMOOTH = 0.06;   // меньше = плавнее/медленнее (0.02..0.2)

const float PRESS_ON = 50.0;       // % включения статуса "сжата"
const float PRESS_OFF = 35.0;      // % выключения
const float DEADBAND = 5.0;        // ниже этого % считаем 0

const unsigned long BLINK_HALF = 300;
const unsigned long BLINK_TIME = 6UL * BLINK_HALF;  // 3 моргания
const unsigned long READ_TIME = 3000;

const int WINDOW = 10;
int readings[WINDOW];
int idx = 0;
long total = 0;

enum Phase { IDLE, BLINK1, REST, BLINK2, MAXP };
Phase phase = IDLE;
unsigned long phaseStart = 0;
long accSum = 0;
long accCount = 0;
int maxSeen = 0;

struct Config { uint16_t magic; int16_t rest; int16_t maxv; };
Config cfg = {0xE0A1, 100, 600};

Servo servo;
float servoPos = ANGLE_MIN;
float pct = 0;
bool pressed = false;
int smoothed = 0;
int raw = 0;

unsigned long lastSample = 0, lastServo = 0, lastSend = 0;

void loadCfg() {
  Config c;
  EEPROM.get(0, c);
  if (c.magic == 0xE0A1 && c.maxv > c.rest) cfg = c;
}

void saveCfg() { EEPROM.put(0, cfg); }

void sendCfg() {
  Serial.print("CAL,"); Serial.print(cfg.rest);
  Serial.print(","); Serial.println(cfg.maxv);
}

void startPhase(Phase p, unsigned long dur, const char* name) {
  phase = p;
  phaseStart = millis();
  Serial.print("PH,"); Serial.print(name);
  Serial.print(","); Serial.println(dur);
}

void handleSerial() {
  static String line;
  while (Serial.available()) {
    char c = Serial.read();
    if (c == '\n') {
      line.trim();
      if (line == "CAL" && phase == IDLE) {
        startPhase(BLINK1, BLINK_TIME, "BLINK1");
      } else if (line == "GET") {
        sendCfg();
      }
      line = "";
    } else if (c != '\r') {
      line += c;
    }
  }
}

void updateCalibration() {
  if (phase == IDLE) { digitalWrite(LED_PIN, LOW); return; }
  unsigned long el = millis() - phaseStart;

  if (phase == BLINK1 || phase == BLINK2) {
    digitalWrite(LED_PIN, ((el / BLINK_HALF) % 2 == 0) ? HIGH : LOW);
    if (el >= BLINK_TIME) {
      digitalWrite(LED_PIN, LOW);
      if (phase == BLINK1) {
        accSum = 0; accCount = 0;
        startPhase(REST, READ_TIME, "REST");
      } else {
        maxSeen = 0;
        startPhase(MAXP, READ_TIME, "MAX");
      }
    }
  } else if (phase == REST) {
    digitalWrite(LED_PIN, LOW);
    if (el >= READ_TIME) {
      cfg.rest = accCount ? (int)(accSum / accCount) : 0;
      startPhase(BLINK2, BLINK_TIME, "BLINK2");
    }
  } else if (phase == MAXP) {
    digitalWrite(LED_PIN, HIGH);
    if (el >= READ_TIME) {
      digitalWrite(LED_PIN, LOW);
      cfg.maxv = maxSeen;
      if (cfg.maxv - cfg.rest < 40) {
        loadCfg();
        Serial.println("ERR,Слишком малая разница покой/максимум. Повторите.");
      } else {
        saveCfg();
      }
      phase = IDLE;
      sendCfg();
      Serial.println("PH,DONE,0");
    }
  }
}

void setup() {
  Serial.begin(115200);
  pinMode(LED_PIN, OUTPUT);
  loadCfg();
  servo.attach(SERVO_PIN);
  servo.writeMicroseconds(500 + (int)(ANGLE_MIN / 180.0 * 2000));
  for (int i = 0; i < WINDOW; i++) readings[i] = 0;
  sendCfg();
}

void loop() {
  unsigned long now = millis();
  handleSerial();

  if (now - lastSample >= 5) {            // ~200 Гц
    lastSample = now;
    raw = analogRead(EMG_PIN);
    total -= readings[idx];
    readings[idx] = raw;
    total += raw;
    idx = (idx + 1) % WINDOW;
    smoothed = total / WINDOW;

    if (phase == REST) { accSum += smoothed; accCount++; }
    if (phase == MAXP && smoothed > maxSeen) maxSeen = smoothed;

    float span = (float)(cfg.maxv - cfg.rest);
    pct = (smoothed - cfg.rest) * 100.0 / span;
    pct = constrain(pct, 0.0, 100.0);
    if (pct < DEADBAND) pct = 0;

    if (!pressed && pct >= PRESS_ON) pressed = true;
    else if (pressed && pct <= PRESS_OFF) pressed = false;
  }

  if (now - lastServo >= 10) {            // плавное движение
    lastServo = now;
    if (phase == IDLE) {
      float target = ANGLE_MIN + (ANGLE_MAX - ANGLE_MIN) * pct / 100.0;
      servoPos += (target - servoPos) * SERVO_SMOOTH;
      servo.writeMicroseconds(500 + (int)(servoPos / 180.0 * 2000));
    }
  }

  updateCalibration();

  if (now - lastSend >= 10) {             // 100 Гц на ПК
    lastSend = now;
    Serial.print("D,");
    Serial.print(now); Serial.print(",");
    Serial.print(raw); Serial.print(",");
    Serial.print(smoothed); Serial.print(",");
    Serial.print(pct, 1); Serial.print(",");
    Serial.println(pressed ? 1 : 0);
  }
}
