#include <Servo.h>
#include <EEPROM.h>

const int EMG_PIN = A0;
const int SERVO_PIN = 9;
const int LED_PIN = LED_BUILTIN;

const int ANGLE_MIN = 20;
const int ANGLE_MAX = 160;
const float SERVO_SMOOTH = 0.06;     // меньше = плавнее (0.02..0.2)

const float PRESS_ON = 50.0;         // % включения статуса "сжата"
const float PRESS_OFF = 35.0;        // % выключения
const float DEADBAND = 5.0;          // ниже этого % считаем 0

const float BASELINE_ALPHA = 0.0005; // слежение за средним уровнем
const float ENV_ALPHA = 0.02;        // сглаживание огибающей (~50 мс при 1 кГц)
const int MIN_SPAN = 60;             // мин. разница максимум-покой (ед. 0.1 АЦП)

const unsigned long BLINK_HALF = 300;
const unsigned long BLINK_TIME = 6UL * BLINK_HALF;  // 3 моргания
const unsigned long READ_TIME = 3000;

enum Phase { IDLE, BLINK1, REST, BLINK2, MAXP };
Phase phase = IDLE;
unsigned long phaseStart = 0;
long accSum = 0;
long accCount = 0;
int maxSeen = 0;

struct Config { uint16_t magic; int16_t rest; int16_t maxv; };
const uint16_t MAGIC = 0xE0A2;
Config cfg = {MAGIC, 20, 300};

Servo servo;
float servoPos = ANGLE_MIN;
float baseline = 512;
float env = 0;
float pct = 0;
bool pressed = false;
int smoothed = 0;
int raw = 0;

unsigned long lastSampleUs = 0;
unsigned long lastServo = 0;
unsigned long lastSend = 0;

void loadCfg() {
  Config c;
  EEPROM.get(0, c);
  if (c.magic == MAGIC && c.maxv > c.rest) cfg = c;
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
      if (cfg.maxv - cfg.rest < MIN_SPAN) {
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

  long s = 0;
  for (int i = 0; i < 300; i++) { s += analogRead(EMG_PIN); delay(2); }
  baseline = s / 300.0;

  lastSampleUs = micros();
  sendCfg();
}

void loop() {
  unsigned long now = millis();
  handleSerial();

  if (micros() - lastSampleUs >= 1000) {       // 1 кГц
    lastSampleUs += 1000;
    int r = analogRead(EMG_PIN);
    baseline += (r - baseline) * BASELINE_ALPHA;
    float rect = fabs(r - baseline);           // выпрямление
    env += (rect - env) * ENV_ALPHA;           // огибающая
    raw = (int)(rect * 10);
    smoothed = (int)(env * 10);                // единицы 0.1 АЦП

    if (phase == REST) { accSum += smoothed; accCount++; }
    if (phase == MAXP && smoothed > maxSeen) maxSeen = smoothed;

    float span = (float)(cfg.maxv - cfg.rest);
    if (span < 1) span = 1;
    pct = (smoothed - cfg.rest) * 100.0 / span;
    pct = constrain(pct, 0.0, 100.0);
    if (pct < DEADBAND) pct = 0;

    if (!pressed && pct >= PRESS_ON) pressed = true;
    else if (pressed && pct <= PRESS_OFF) pressed = false;
  }

  if (now - lastServo >= 10) {                 // плавное движение
    lastServo = now;
    if (phase == IDLE) {
      float target = ANGLE_MIN + (ANGLE_MAX - ANGLE_MIN) * pct / 100.0;
      servoPos += (target - servoPos) * SERVO_SMOOTH;
      servo.writeMicroseconds(500 + (int)(servoPos / 180.0 * 2000));
    }
  }

  updateCalibration();

  if (now - lastSend >= 10) {                  // 100 Гц на ПК
    lastSend = now;
    Serial.print("D,");
    Serial.print(now); Serial.print(",");
    Serial.print(raw); Serial.print(",");
    Serial.print(smoothed); Serial.print(",");
    Serial.print(pct, 1); Serial.print(",");
    Serial.println(pressed ? 1 : 0);
  }
}
