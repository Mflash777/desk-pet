/*
  Desk Pet  -  starter sketch for the Desk Pet carrier board

  Hardware (matches the PCB):
    ESP32-S3 dev kit (44 pins, two USB-C ports)
    SSD1306 128x64 OLED  (I2C 0x3C)   SDA = GPIO8, SCL = GPIO9
    MPU6050 GY-521       (I2C 0x68)   same I2C bus
    6x WS2812B LEDs                   GPIO10
    Passive buzzer                    GPIO7
    Touch pads                        left GPIO12, right GPIO4

  No libraries to install. Board: "ESP32S3 Dev Module".
  Keep your hands off the touch pads for the first second after power-up.

  Not used yet: spool weight (GPIO5, 6), printer serial (GPIO17, 18).
*/
#include <Wire.h>

const int SDA_PIN = 8, SCL_PIN = 9, LED_PIN = 10, BUZZER_PIN = 7;
const int TOUCH_LEFT_PIN = 12, TOUCH_RIGHT_PIN = 4;
const uint8_t OLED_ADDR = 0x3C, IMU_ADDR = 0x68;

const int LED_COUNT = 6;
const uint8_t LED_MAX = 60;          // out of 255. Keep low: the LEDs share the dev kit's USB power
const float TOUCH_RATIO = 1.08;      // touched = this much above the resting value. Raise if it triggers by itself
const uint32_t FRAME_MS = 40;

enum Mood { CALM, HAPPY, SURPRISED, DIZZY, SLEEPY };
const char *MOOD_NAMES[] = {"calm", "happy", "surprised", "dizzy", "sleepy"};

struct Senses {
  bool touchLeft, touchRight;
  bool moving;                       // picked up or bumped in the last half second
  bool shaken;                       // shaken hard in the last second and a half
  uint32_t idleMs;                   // time since the last touch or movement
};

// ---------------------------------------------------------------- personality

// Runs every frame. Decides how the pet feels from what it senses.
Mood chooseMood(const Senses &s) {
  // TODO(human): add rules for DIZZY, SURPRISED and SLEEPY. The first match wins.
  if (s.touchLeft || s.touchRight) return HAPPY;
  return CALM;
}

// ---------------------------------------------------------------- OLED

uint8_t frame[1024];
bool oledOk = false;

void oledCommands(const uint8_t *c, size_t n) {
  Wire.beginTransmission(OLED_ADDR);
  Wire.write((uint8_t)0x00);
  Wire.write(c, n);
  Wire.endTransmission();
}

bool oledBegin() {
  Wire.beginTransmission(OLED_ADDR);
  if (Wire.endTransmission() != 0) return false;
  const uint8_t init[] = {0xAE, 0xD5, 0x80, 0xA8, 0x3F, 0xD3, 0x00, 0x40, 0x8D, 0x14, 0x20, 0x00, 0xA1,
                          0xC8, 0xDA, 0x12, 0x81, 0x8F, 0xD9, 0xF1, 0xDB, 0x40, 0xA4, 0xA6, 0x2E, 0xAF};
  oledCommands(init, sizeof(init));
  return true;
}

void oledShow() {
  const uint8_t window[] = {0x21, 0, 127, 0x22, 0, 7};
  oledCommands(window, sizeof(window));
  for (int i = 0; i < 1024; i += 64) {
    Wire.beginTransmission(OLED_ADDR);
    Wire.write((uint8_t)0x40);
    Wire.write(frame + i, 64);
    Wire.endTransmission();
  }
}

void pixel(int x, int y, bool on = true) {
  if (x < 0 || x > 127 || y < 0 || y > 63) return;
  uint8_t bit = 1 << (y & 7);
  if (on) frame[x + (y >> 3) * 128] |= bit;
  else frame[x + (y >> 3) * 128] &= ~bit;
}

void disc(int cx, int cy, int r, bool on = true) {
  for (int y = -r; y <= r; y++)
    for (int x = -r; x <= r; x++)
      if (x * x + y * y <= r * r) pixel(cx + x, cy + y, on);
}

// A filled box with rounded corners, centred on cx, cy.
void roundBox(int cx, int cy, int w, int h, int r) {
  r = min(r, min(w, h) / 2);
  for (int y = 0; y < h; y++)
    for (int x = 0; x < w; x++) {
      int dx = max(max(r - x, x - (w - 1 - r)), 0), dy = max(max(r - y, y - (h - 1 - r)), 0);
      if (dx * dx + dy * dy <= r * r) pixel(cx - w / 2 + x, cy - h / 2 + y);
    }
}

// ---------------------------------------------------------------- face

void drawEye(int cx, int cy, Mood mood, bool blink) {
  if (mood == DIZZY) {                                  // X
    for (int i = -9; i <= 9; i++)
      for (int t = -1; t <= 1; t++) { pixel(cx + i + t, cy + i); pixel(cx + i + t, cy - i); }
  } else if (mood == HAPPY) {                           // ^
    disc(cx, cy + 4, 13);
    disc(cx, cy + 9, 13, false);
  } else if (mood == SLEEPY || blink) {
    roundBox(cx, cy + 4, 26, 4, 2);
  } else if (mood == SURPRISED) {
    disc(cx, cy, 14);
    disc(cx, cy, 5, false);
  } else {
    roundBox(cx, cy, 22, 28, 9);
  }
}

void drawFace(Mood mood, uint32_t now) {
  static uint32_t nextBlink = 2000, nextLook = 3000;
  static int look = 0;
  bool blink = now >= nextBlink;
  if (now >= nextBlink + 130) nextBlink = now + random(1800, 5000);
  if (now >= nextLook) { look = random(-1, 2) * 6; nextLook = now + random(1500, 4000); }

  int dx = mood == CALM ? look : mood == DIZZY ? (int)(5 * sinf(now / 90.0f)) : 0;
  int dy = mood == SLEEPY ? (int)(2 * sinf(now / 700.0f)) : 0;

  memset(frame, 0, sizeof(frame));
  drawEye(36 + dx, 24 + dy, mood, blink);
  drawEye(92 + dx, 24 + dy, mood, blink);

  if (mood == SURPRISED) {
    disc(64, 53, 6);
    disc(64, 53, 3, false);
  } else if (mood == SLEEPY || mood == DIZZY) {
    roundBox(64 + dx, 53, 12, 3, 1);
  } else {                                              // smile, wider when happy
    int w = mood == HAPPY ? 12 : 8;
    for (int x = -w; x <= w; x++)
      for (int t = 0; t < 3; t++) pixel(64 + dx + x, 56 - x * x * 6 / (w * w) + t);
  }
  oledShow();
}

// ---------------------------------------------------------------- LEDs

rmt_data_t ledBits[LED_COUNT * 24];
bool ledsOk = false;

void ledsShow(const uint8_t rgb[LED_COUNT][3]) {
  if (!ledsOk) return;
  int n = 0;
  for (int i = 0; i < LED_COUNT; i++) {
    uint32_t grb = (uint32_t)rgb[i][1] << 16 | (uint32_t)rgb[i][0] << 8 | rgb[i][2];
    for (int b = 23; b >= 0; b--, n++) {                // one tick is 0.1 us
      bool one = grb >> b & 1;
      ledBits[n].level0 = 1; ledBits[n].duration0 = one ? 8 : 4;
      ledBits[n].level1 = 0; ledBits[n].duration1 = one ? 4 : 8;
    }
  }
  rmtWrite(LED_PIN, ledBits, n, 20);
}

void drawLeds(Mood mood, uint32_t now) {
  static const uint8_t COLORS[][3] = {{0, 120, 255}, {255, 60, 120}, {255, 200, 0}, {160, 0, 255}, {20, 20, 90}};
  uint8_t rgb[LED_COUNT][3];
  for (int i = 0; i < LED_COUNT; i++) {
    float speed = mood == SLEEPY ? 1500.0f : mood == CALM ? 900.0f : 180.0f;
    float glow = 0.35f + 0.65f * (0.5f + 0.5f * sinf(now / speed + i * 0.9f));
    for (int c = 0; c < 3; c++) rgb[i][c] = COLORS[mood][c] * glow * LED_MAX / 255;
  }
  ledsShow(rgb);
}

// ---------------------------------------------------------------- sound

// tone() queues notes in the background, so the face keeps moving.
void playMood(Mood mood) {
  switch (mood) {
    case HAPPY:     tone(BUZZER_PIN, 1047, 70); tone(BUZZER_PIN, 1319, 70); tone(BUZZER_PIN, 1568, 110); break;
    case SURPRISED: tone(BUZZER_PIN, 900, 60); tone(BUZZER_PIN, 1800, 120); break;
    case DIZZY:     tone(BUZZER_PIN, 900, 90); tone(BUZZER_PIN, 700, 90); tone(BUZZER_PIN, 500, 160); break;
    case SLEEPY:    tone(BUZZER_PIN, 520, 160); tone(BUZZER_PIN, 390, 260); break;
    default: break;
  }
}

// ---------------------------------------------------------------- senses

bool imuOk = false;
float restLeft = 0, restRight = 0;

void imuWrite(uint8_t reg, uint8_t value) {
  Wire.beginTransmission(IMU_ADDR);
  Wire.write(reg);
  Wire.write(value);
  Wire.endTransmission();
}

bool imuBegin() {
  Wire.beginTransmission(IMU_ADDR);
  if (Wire.endTransmission() != 0) return false;
  imuWrite(0x6B, 0x00);                                 // wake up
  imuWrite(0x1C, 0x08);                                 // +/- 4 g
  imuWrite(0x1A, 0x03);                                 // smooth out vibration
  delay(50);
  return true;
}

// Total acceleration in g. Sitting still reads about 1. Negative means the read failed.
float imuForce() {
  Wire.beginTransmission(IMU_ADDR);
  Wire.write((uint8_t)0x3B);
  if (Wire.endTransmission(false) != 0 || Wire.requestFrom(IMU_ADDR, (uint8_t)6) != 6) return -1;
  float sum = 0;
  for (int i = 0; i < 3; i++) {
    uint8_t hi = Wire.read(), lo = Wire.read();
    float g = (int16_t)(hi << 8 | lo) / 8192.0f;
    sum += g * g;
  }
  return sqrtf(sum);
}

bool touched(int pin, float &rest) {
  float value = touchRead(pin);
  if (value > rest * TOUCH_RATIO) return true;
  rest += (value - rest) * 0.02f;                       // follow slow drift from heat and humidity
  return false;
}

Senses readSenses(uint32_t now) {
  static uint32_t lastMove = 0, lastShake = 0, lastActive = 0;
  static float rest = -1;                               // each sensor's own idea of 1 g
  static bool everMoved = false, everShook = false;

  Senses s;
  s.touchLeft = touched(TOUCH_LEFT_PIN, restLeft);
  s.touchRight = touched(TOUCH_RIGHT_PIN, restRight);

  float force = imuOk ? imuForce() : -1;
  if (force >= 0) {
    if (rest < 0) rest = force;
    float change = fabsf(force - rest);
    rest += (force - rest) * 0.01f;
    if (change > 0.12f) { lastMove = now; everMoved = true; }
    if (change > 0.90f) { lastShake = now; everShook = true; }
  }
  s.moving = everMoved && now - lastMove < 500;
  s.shaken = everShook && now - lastShake < 1500;

  if (s.touchLeft || s.touchRight || s.moving) lastActive = now;
  s.idleMs = now - lastActive;
  return s;
}

// ---------------------------------------------------------------- main

void setup() {
  Serial.begin(115200);
  Wire.begin(SDA_PIN, SCL_PIN);
  Wire.setClock(400000);
  randomSeed(esp_random());

  oledOk = oledBegin();
  imuOk = imuBegin();
  ledsOk = rmtInit(LED_PIN, RMT_TX_MODE, RMT_MEM_NUM_BLOCKS_1, 10000000);
  Serial.printf("OLED %s, motion sensor %s, LEDs %s\n", oledOk ? "ok" : "NOT FOUND",
                imuOk ? "ok" : "NOT FOUND", ledsOk ? "ok" : "FAILED");

  for (int i = 0; i < 40; i++) {                        // learn what "not touched" looks like
    restLeft += touchRead(TOUCH_LEFT_PIN) / 40.0f;
    restRight += touchRead(TOUCH_RIGHT_PIN) / 40.0f;
    delay(20);
  }
  Serial.printf("touch resting values: left %.0f, right %.0f\n", restLeft, restRight);
}

void loop() {
  static uint32_t lastFrame = 0;
  static Mood mood = CALM;
  uint32_t now = millis();
  if (now - lastFrame < FRAME_MS) return;
  lastFrame = now;

  Mood next = chooseMood(readSenses(now));
  if (next != mood) {
    mood = next;
    Serial.printf("mood: %s\n", MOOD_NAMES[mood]);
    playMood(mood);
  }
  if (oledOk) drawFace(mood, now);
  drawLeds(mood, now);
}
