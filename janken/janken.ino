#include <Arduino.h>
#include <Wire.h>
#include <EEPROM.h>

// ピン配置（横画面：青が右）
// 0:黄(下/チョキ), 1:緑(左/グー), 2:赤(上/スタート), 3:青(右/パー)
const uint8_t ledPins[4] = {PIN_PA1, PIN_PA2, PIN_PA3, PIN_PA4};
const uint8_t btnPins[4] = {PIN_PA7, PIN_PA6, PIN_PA5, PIN_PB3};
const uint8_t spkPin     = PIN_PB2;
constexpr uint8_t OLED_ADDR = 0x3C;

// ボタン番号 -> 方向 (0:上, 1:右, 2:下, 3:左)
const uint8_t BTN_TO_DIR[4] = {2, 3, 0, 1};

uint8_t pageBuf[128];

// 16x16 手のアイコン（0:グー, 1:チョキ, 2:パー）
const uint16_t HAND_BMP[3][16] PROGMEM = {
  {0x0000,0x36D8,0x4924,0x4924,0x4924,0x7FFC,0x8004,0xBF04,0xC084,0xC084,0x7F08,0x4008,0x2010,0x1FE0,0x1020,0x0000},
  {0x0C30,0x1248,0x1248,0x1248,0x1248,0x12CE,0x1029,0x103E,0x7F02,0x8082,0x8084,0x7F04,0x2008,0x1FF0,0x1020,0x0000},
  {0x0660,0x3556,0x5555,0x5555,0x5555,0x5555,0x4925,0xC001,0xA001,0x9002,0x4802,0x2004,0x1008,0x1FF0,0x1020,0x0000}
};

// 3x5 数字・記号フォント
const uint16_t DIGIT_3X5[10] PROGMEM = {
  0x7B6F, 0x2C97, 0x73E7, 0x73CF, 0x5BE9,
  0x79CF, 0x79EF, 0x7252, 0x7BEF, 0x7BCF
};

uint16_t getAscii3x5(char c) {
  if (c >= '0' && c <= '9') return pgm_read_word(&DIGIT_3X5[c - '0']);
  switch (c) {
    case '!': return 0x2482; case '?': return 0x6282;
    case ':': return 0x0410; case '+': return 0x05D0;
    case '<': return 0x1491; case '>': return 0x4454;
    case '^': return 0x2A00; case 'v': return 0x002A;
    case 'C': return 0x3923; case 'O': return 0x7B6F;
    case 'P': return 0x6B64; case 'U': return 0x5B6F;
    case 'Y': return 0x5B52; default:  return 0x0000;
  }
}

// 使うカタカナ38文字だけ PROGMEM に保持（SRAM消費ゼロ）
constexpr uint8_t KANA_COUNT = 38;
const uint16_t KANA_CP[KANA_COUNT] PROGMEM = {
  0x30A2,0x30A4,0x30A6,0x30AA,0x30AB,0x30AD,0x30B0,0x30B1,
  0x30B3,0x30B5,0x30B7,0x30B8,0x30B9,0x30BA,0x30BB,0x30BF,
  0x30C1,0x30C3,0x30C6,0x30C7,0x30C8,0x30C9,0x30CF,0x30D1,
  0x30D3,0x30D9,0x30DB,0x30DE,0x30DF,0x30E2,0x30E3,0x30E6,
  0x30E7,0x30E8,0x30EC,0x30ED,0x30F3,0x30FC
};

const uint8_t KANA_BMP[KANA_COUNT][8] PROGMEM = {
  {0xFE,0x04,0x18,0x10,0x10,0x20,0x40,0x00}, // ア
  {0x0C,0x18,0x30,0x50,0x10,0x10,0x10,0x00}, // イ
  {0x10,0x7E,0x42,0x42,0x04,0x08,0x30,0x00}, // ウ
  {0x08,0xFE,0x08,0x18,0x28,0x48,0x18,0x00}, // オ
  {0x10,0x7C,0x14,0x14,0x24,0x4C,0x80,0x00}, // カ
  {0x10,0x7C,0x10,0xFE,0x08,0x08,0x04,0x00}, // キ
  {0x25,0x75,0x48,0x08,0x10,0x20,0x40,0x00}, // グ
  {0x20,0x7E,0x48,0x08,0x08,0x10,0x20,0x00}, // ケ
  {0x00,0x7E,0x02,0x02,0x02,0x7E,0x00,0x00}, // コ
  {0x24,0xFE,0x24,0x24,0x04,0x08,0x10,0x00}, // サ
  {0x40,0x22,0x44,0x24,0x08,0x10,0x60,0x00}, // シ
  {0x45,0x25,0x42,0x24,0x08,0x10,0x60,0x00}, // ジ
  {0x7C,0x04,0x08,0x10,0x28,0x44,0x82,0x00}, // ス
  {0x75,0x0D,0x08,0x10,0x28,0x44,0x82,0x00}, // ズ
  {0x20,0x20,0xFE,0x22,0x24,0x20,0x1E,0x00}, // セ
  {0x20,0x7C,0x44,0x28,0x18,0x20,0x40,0x00}, // タ
  {0x1C,0x70,0x10,0xFE,0x10,0x20,0x40,0x00}, // チ
  {0x00,0x00,0x52,0x22,0x04,0x08,0x30,0x00}, // ッ
  {0x7C,0x00,0xFE,0x10,0x10,0x20,0x40,0x00}, // テ
  {0x75,0x05,0xFE,0x10,0x10,0x20,0x40,0x00}, // デ
  {0x20,0x20,0x38,0x24,0x20,0x20,0x20,0x00}, // ト
  {0x25,0x25,0x38,0x24,0x20,0x20,0x20,0x00}, // ド
  {0x00,0x24,0x24,0x42,0x42,0x81,0x00,0x00}, // ハ
  {0x07,0x25,0x27,0x40,0x48,0x84,0x02,0x00}, // パ
  {0x25,0x25,0x3C,0x20,0x20,0x3E,0x00,0x00}, // ビ
  {0x05,0x25,0x50,0x88,0x04,0x02,0x00,0x00}, // ベ
  {0x10,0xFE,0x10,0x54,0x92,0x10,0x30,0x00}, // ホ
  {0xFE,0x02,0x04,0x28,0x10,0x08,0x00,0x00}, // マ
  {0x78,0x04,0x78,0x04,0x3C,0x02,0x00,0x00}, // ミ
  {0x7C,0x10,0xFE,0x10,0x10,0x1E,0x00,0x00}, // モ
  {0x00,0x20,0x7C,0x24,0x28,0x10,0x00,0x00}, // ャ
  {0x7C,0x04,0x04,0x04,0x04,0xFE,0x00,0x00}, // ユ
  {0x00,0x3C,0x04,0x3C,0x04,0x3C,0x00,0x00}, // ョ
  {0x7C,0x04,0x7C,0x04,0x7C,0x00,0x00,0x00}, // ヨ
  {0x40,0x40,0x40,0x42,0x44,0x78,0x00,0x00}, // レ
  {0x7C,0x44,0x44,0x44,0x7C,0x00,0x00,0x00}, // ロ
  {0x40,0x20,0x02,0x04,0x08,0x70,0x00,0x00}, // ン
  {0x00,0x00,0x00,0xFE,0x00,0x00,0x00,0x00}  // ー
};

int8_t findKanaIdx(uint16_t cp) {
  for (uint8_t i = 0; i < KANA_COUNT; i++) {
    if (pgm_read_word(&KANA_CP[i]) == cp) return (int8_t)i;
  }
  return -1;
}

constexpr uint8_t STATE_TITLE     = 0;
constexpr uint8_t STATE_RPS_WAIT  = 1;
constexpr uint8_t STATE_RPS_SHOW  = 2;
constexpr uint8_t STATE_HOI_WAIT  = 3;
constexpr uint8_t STATE_HOI_SHOW  = 4;
constexpr uint8_t STATE_GAME_OVER = 5;

uint8_t state = STATE_TITLE;
unsigned long stateStartMs = 0;
uint16_t hoiTimeLimit = 2200;

uint8_t playerHand = 0, cpuHand = 0, rpsResult = 0;
uint8_t playerDir  = 0, cpuDir  = 0, hoiOutcome = 0;
uint8_t streak     = 0, bestStreak = 0;

bool prevHeld[4] = {false, false, false, false};
bool dirty = true;

void oledCmd(uint8_t c) {
  Wire.beginTransmission(OLED_ADDR);
  Wire.write(0x00);
  Wire.write(c);
  Wire.endTransmission();
}

void oledInit() {
  oledCmd(0xAE);
  oledCmd(0xD5); oledCmd(0x80);
  oledCmd(0xA8); oledCmd(0x3F);
  oledCmd(0xD3); oledCmd(0x00);
  oledCmd(0x40);
  oledCmd(0x8D); oledCmd(0x14);
  oledCmd(0x20); oledCmd(0x02);
  oledCmd(0xA1);
  oledCmd(0xC8);
  oledCmd(0xDA); oledCmd(0x12);
  oledCmd(0x81); oledCmd(0xCF);
  oledCmd(0xD9); oledCmd(0xF1);
  oledCmd(0xDB); oledCmd(0x40);
  oledCmd(0xA4);
  oledCmd(0xA6);
  oledCmd(0xAF);
}

void bufSetPixel(uint8_t page, int16_t lx, int16_t ly, bool on) {
  if (lx < 0 || lx >= 128 || ly < 0 || ly >= 64) return;
  if ((ly >> 3) != page) return;
  uint8_t mask = 1 << (ly & 7);
  if (on) pageBuf[lx] |= mask;
  else    pageBuf[lx] &= ~mask;
}

void drawHLine(uint8_t page, int16_t x0, int16_t x1, int16_t ly) {
  for (int16_t x = x0; x <= x1; x++) bufSetPixel(page, x, ly, true);
}

void drawBox(uint8_t page, int16_t x, int16_t y, int16_t w, int16_t h) {
  for (int16_t i = 0; i < w; i++) {
    bufSetPixel(page, x + i, y, true);
    bufSetPixel(page, x + i, y + h - 1, true);
  }
  for (int16_t j = 0; j < h; j++) {
    bufSetPixel(page, x, y + j, true);
    bufSetPixel(page, x + w - 1, y + j, true);
  }
}

void drawStr(uint8_t page, int16_t x, int16_t y, const char* s, uint8_t scale) {
  while (*s) {
    uint8_t b0 = (uint8_t)*s++;
    if (b0 == ' ') {
      x += 3 * scale;
      continue;
    }
    if ((b0 & 0xE0) == 0xE0 && s[0] && s[1]) {
      uint8_t b1 = (uint8_t)*s++;
      uint8_t b2 = (uint8_t)*s++;
      uint16_t cp = ((uint16_t)(b0 & 0x0F) << 12) | ((uint16_t)(b1 & 0x3F) << 6) | (b2 & 0x3F);
      int8_t idx = findKanaIdx(cp);
      if (idx >= 0) {
        for (uint8_t r = 0; r < 8; r++) {
          uint8_t row = pgm_read_byte(&KANA_BMP[idx][r]);
          for (uint8_t c = 0; c < 8; c++) {
            if ((row & (0x80 >> c)) != 0) {
              for (uint8_t sy = 0; sy < scale; sy++) {
                for (uint8_t sx = 0; sx < scale; sx++) {
                  bufSetPixel(page, x + c * scale + sx, y + r * scale + sy, true);
                }
              }
            }
          }
        }
      }
      x += 8 * scale;
    } else {
      uint16_t g = getAscii3x5((char)b0);
      for (uint8_t r = 0; r < 5; r++) {
        for (uint8_t c = 0; c < 3; c++) {
          if ((g & (0x4000 >> (r * 3 + c))) != 0) {
            for (uint8_t sy = 0; sy < scale; sy++) {
              for (uint8_t sx = 0; sx < scale; sx++) {
                bufSetPixel(page, x + c * scale + sx, y + (r + 1) * scale + sy, true);
              }
            }
          }
        }
      }
      x += 4 * scale;
    }
  }
}

void drawNum2(uint8_t page, int16_t x, int16_t y, uint8_t val) {
  if (val > 99) val = 99;
  char buf[3] = { (char)('0' + val / 10), (char)('0' + val % 10), '\0' };
  drawStr(page, x, y, buf, 1);
}

void drawHand32(uint8_t page, int16_t x0, int16_t y0, uint8_t hand) {
  for (uint8_t r = 0; r < 16; r++) {
    uint16_t bits = pgm_read_word(&HAND_BMP[hand][r]);
    for (uint8_t c = 0; c < 16; c++) {
      if ((bits & (0x8000U >> c)) != 0) {
        int16_t px = x0 + c * 2;
        int16_t py = y0 + r * 2;
        bufSetPixel(page, px, py, true);
        bufSetPixel(page, px + 1, py, true);
        bufSetPixel(page, px, py + 1, true);
        bufSetPixel(page, px + 1, py + 1, true);
      }
    }
  }
}

void drawArrow32(uint8_t page, int16_t x0, int16_t y0, uint8_t dir) {
  static const int8_t DX[4] = {0, 1, 0, -1};
  static const int8_t DY[4] = {-1, 0, 1, 0};
  int16_t cx = x0 + 16, cy = y0 + 16;
  int8_t dx = DX[dir & 3], dy = DY[dir & 3];
  int8_t px = -dy, py = dx;
  for (int8_t t = -10; t <= 10; t++) {
    for (int8_t w = -2; w <= 2; w++) {
      bufSetPixel(page, cx + dx * t + px * w, cy + dy * t + py * w, true);
    }
  }
  for (int8_t t = 2; t <= 12; t++) {
    int8_t hw = 12 - t;
    for (int8_t w = -hw; w <= hw; w++) {
      bufSetPixel(page, cx + dx * t + px * w, cy + dy * t + py * w, true);
    }
  }
}

void drawFace32(uint8_t page, int16_t x0, int16_t y0, int8_t dir, uint8_t mood) {
  int16_t cx = x0 + 15, cy = y0 + 15;
  for (int16_t y = -14; y <= 14; y++) {
    for (int16_t x = -14; x <= 14; x++) {
      int16_t d2 = x * x + y * y;
      if (d2 >= 165 && d2 <= 205) bufSetPixel(page, cx + x, cy + y, true);
    }
  }
  int8_t ox = (dir == 1) ? 4 : (dir == 3) ? -4 : 0;
  int8_t oy = (dir == 2) ? 4 : (dir == 0) ? -4 : 0;
  for (int8_t s = -1; s <= 1; s += 2) {
    int16_t ex = cx + s * 5 + ox, ey = cy - 2 + oy;
    for (int8_t dy = -1; dy <= 1; dy++) {
      for (int8_t dx = -1; dx <= 1; dx++) {
        bufSetPixel(page, ex + dx, ey + dy, true);
      }
    }
  }
  for (int8_t mx = -4; mx <= 4; mx++) {
    int8_t my = 5 + oy;
    if (mood == 1 && abs(mx) >= 3) my--;
    if (mood == 2 && abs(mx) >= 3) my++;
    bufSetPixel(page, cx + mx + ox, cy + my, true);
  }
}

void renderOnePage(uint8_t page) {
  memset(pageBuf, 0, sizeof(pageBuf));

  drawStr(page, 2, 1, "YOU", 1);
  drawNum2(page, 24, 1, streak);
  drawStr(page, 32, 1, "レン", 1);
  drawStr(page, 56, 1, "ベスト", 1);
  drawNum2(page, 80, 1, bestStreak);
  drawStr(page, 114, 1, "CPU", 1);
  drawHLine(page, 0, 127, 9);

  if (state == STATE_TITLE) {
    drawHand32(page, 8, 14, 0);
    drawStr(page, 44, 17, "ジャン", 1);
    drawStr(page, 44, 28, "ケンホイ!", 1);
    drawHand32(page, 88, 14, 2);
    drawHLine(page, 0, 127, 52);
    drawStr(page, 29, 55, "アカデ スタート!", 1);
  } else if (state == STATE_RPS_WAIT) {
    drawBox(page, 10, 16, 28, 28); drawStr(page, 21, 24, "?", 2);
    drawStr(page, 44, 18, "ジャン", 1);
    drawStr(page, 48, 29, "ケン!", 1);
    drawBox(page, 90, 16, 28, 28); drawStr(page, 101, 24, "?", 2);
    drawHLine(page, 0, 127, 52);
    drawStr(page, 19, 55, "<グー vチョキ >パー", 1);
  } else if (state == STATE_RPS_SHOW) {
    drawHand32(page, 8, 14, playerHand);
    drawHand32(page, 88, 14, cpuHand);
    drawHLine(page, 0, 127, 52);
    if (rpsResult == 0) {
      drawStr(page, 46, 25, "アイコ!", 1);
      drawStr(page, 31, 55, "モウ イッカイ!", 1);
    } else if (rpsResult == 1) {
      drawStr(page, 48, 25, "カチ!", 1);
      drawStr(page, 32, 55, "ユビデ サセ!", 1);
    } else {
      drawStr(page, 48, 25, "マケ!", 1);
      drawStr(page, 27, 55, "カオデ ヨケロ!", 1);
    }
  } else if (state == STATE_HOI_WAIT) {
    if (rpsResult == 1) {
      drawBox(page, 10, 16, 28, 28); drawStr(page, 21, 24, "?", 2);
      drawStr(page, 50, 18, "ホイ!", 1);
      drawStr(page, 48, 29, "サセ!", 1);
      drawFace32(page, 88, 14, -1, 0);
    } else {
      drawFace32(page, 8, 14, -1, 0);
      drawStr(page, 50, 18, "ホイ!", 1);
      drawStr(page, 45, 29, "ヨケロ!", 1);
      drawBox(page, 90, 16, 28, 28); drawStr(page, 101, 24, "?", 2);
    }
    unsigned long elapsed = millis() - stateStartMs;
    uint8_t barW = (elapsed >= hoiTimeLimit) ? 0
      : (uint8_t)(((unsigned long)(hoiTimeLimit - elapsed) * 124UL) / hoiTimeLimit);
    if (barW > 0) {
      drawHLine(page, 2, 2 + barW, 50);
      drawHLine(page, 2, 2 + barW, 51);
    }
    drawHLine(page, 0, 127, 53);
    drawStr(page, (rpsResult == 1) ? 30 : 26, 55, (rpsResult == 1) ? "^ > v < サセ!" : "^ > v < ヨケロ!", 1);
  } else if (state == STATE_HOI_SHOW || state == STATE_GAME_OVER) {
    if (rpsResult == 1) {
      drawArrow32(page, 8, 14, playerDir);
      drawFace32(page, 88, 14, cpuDir, (hoiOutcome == 1) ? 2 : 1);
    } else {
      drawFace32(page, 8, 14, playerDir, (hoiOutcome == 2) ? 2 : 1);
      drawArrow32(page, 88, 14, cpuDir);
    }
    drawHLine(page, 0, 127, 52);
    if (hoiOutcome == 1) {
      drawStr(page, 48, 25, "カチ!", 1);
      drawStr(page, 24, 55, "レンショウ +1 !", 1);
    } else if (hoiOutcome == 2) {
      drawStr(page, 48, 25, "マケ!", 1);
      if (state == STATE_GAME_OVER) {
        drawStr(page, 29, 55, "アカデ スタート!", 1);
      } else {
        drawStr(page, 31, 55, "レンショウ 0", 1);
      }
    } else {
      drawStr(page, 46, 25, "ハズレ", 1);
      drawStr(page, 31, 55, "モウ イッカイ!", 1);
    }
  }

  oledCmd(0xB0 | (page & 0x07));
  oledCmd(0x00);
  oledCmd(0x10);
  for (uint8_t chunk = 0; chunk < 4; chunk++) {
    Wire.beginTransmission(OLED_ADDR);
    Wire.write(0x40);
    for (uint8_t i = 0; i < 32; i++) {
      Wire.write(pageBuf[chunk * 32 + i]);
    }
    Wire.endTransmission();
  }
}

void renderAll() {
  for (uint8_t p = 0; p < 8; p++) renderOnePage(p);
}

void judgeHoi(unsigned long now) {
  cpuDir = random(0, 4);
  if (playerDir == cpuDir) {
    if (rpsResult == 1) {
      hoiOutcome = 1;
      if (streak < 99) streak++;
      if (streak > bestStreak) {
        bestStreak = streak;
        EEPROM.update(0, bestStreak);
      }
      tone(spkPin, 784, 80);
      delay(90);
      tone(spkPin, 1046, 160);
    } else {
      hoiOutcome = 2;
      streak = 0;
      tone(spkPin, 220, 120);
      delay(130);
      tone(spkPin, 150, 220);
    }
  } else {
    hoiOutcome = 0;
    tone(spkPin, 440, 80);
  }
  state = STATE_HOI_SHOW;
  stateStartMs = now;
  dirty = true;
}

void setup() {
  delay(300);
  for (uint8_t i = 0; i < 4; i++) {
    pinMode(ledPins[i], OUTPUT);
    pinMode(btnPins[i], INPUT_PULLUP);
  }
  pinMode(spkPin, OUTPUT);

  Wire.begin();
  Wire.setClock(400000);
  oledInit();

  bestStreak = EEPROM.read(0);
  if (bestStreak > 99) bestStreak = 0;

  randomSeed(micros());
  renderAll();
  dirty = false;
  tone(spkPin, 660, 80);
}

void loop() {
  unsigned long now = millis();
  bool held[4];
  bool pressed[4];

  for (uint8_t i = 0; i < 4; i++) {
    held[i] = (digitalRead(btnPins[i]) == LOW);
    pressed[i] = held[i] && !prevHeld[i];
    prevHeld[i] = held[i];
  }

  bool ledOn[4] = {held[0], held[1], held[2], held[3]};
  if (state == STATE_TITLE || state == STATE_GAME_OVER) {
    if (((now / 300) % 2) == 0) ledOn[2] = true;
  } else if (state == STATE_RPS_WAIT) {
    static const uint8_t order[3] = {1, 0, 3};
    ledOn[order[(now / 180) % 3]] = true;
  } else if (state == STATE_HOI_WAIT) {
    ledOn[(now / 100) % 4] = true;
  } else if (state == STATE_HOI_SHOW && hoiOutcome == 1) {
    bool flash = ((now / 120) % 2) == 0;
    for (uint8_t i = 0; i < 4; i++) ledOn[i] = flash;
  }
  for (uint8_t i = 0; i < 4; i++) {
    digitalWrite(ledPins[i], ledOn[i] ? HIGH : LOW);
  }

  if (state == STATE_TITLE) {
    if (pressed[2]) {
      randomSeed(micros() ^ now);
      streak = 0;
      state = STATE_RPS_WAIT;
      stateStartMs = now;
      tone(spkPin, 587, 70);
      dirty = true;
    }
  } else if (state == STATE_RPS_WAIT) {
    int8_t chosen = -1;
    if (pressed[1]) chosen = 0;      // 緑(左): グー
    else if (pressed[0]) chosen = 1; // 黄(下): チョキ
    else if (pressed[3]) chosen = 2; // 青(右): パー

    if (chosen >= 0) {
      playerHand = (uint8_t)chosen;
      cpuHand = random(0, 3);
      if (playerHand == cpuHand) {
        rpsResult = 0;
        tone(spkPin, 440, 90);
      } else if ((playerHand == 0 && cpuHand == 1) ||
                 (playerHand == 1 && cpuHand == 2) ||
                 (playerHand == 2 && cpuHand == 0)) {
        rpsResult = 1;
        tone(spkPin, 880, 90);
      } else {
        rpsResult = 2;
        tone(spkPin, 294, 90);
      }
      state = STATE_RPS_SHOW;
      stateStartMs = now;
      dirty = true;
    }
  } else if (state == STATE_RPS_SHOW) {
    if (now - stateStartMs >= 950) {
      if (rpsResult == 0) {
        state = STATE_RPS_WAIT;
      } else {
        uint16_t sub = (uint16_t)streak * 130;
        hoiTimeLimit = (sub >= 1300) ? 900 : (2200 - sub);
        state = STATE_HOI_WAIT;
        tone(spkPin, 659, 60);
      }
      stateStartMs = now;
      dirty = true;
    }
  } else if (state == STATE_HOI_WAIT) {
    dirty = true;
    int8_t chosenDir = -1;
    for (uint8_t i = 0; i < 4; i++) {
      if (pressed[i]) { chosenDir = BTN_TO_DIR[i]; break; }
    }
    if (chosenDir >= 0) {
      playerDir = (uint8_t)chosenDir;
      judgeHoi(now);
    } else if (now - stateStartMs >= hoiTimeLimit) {
      playerDir = random(0, 4);
      judgeHoi(now);
    }
  } else if (state == STATE_HOI_SHOW) {
    if (now - stateStartMs >= 1100) {
      state = (hoiOutcome == 2) ? STATE_GAME_OVER : STATE_RPS_WAIT;
      stateStartMs = now;
      dirty = true;
    }
  } else if (state == STATE_GAME_OVER) {
    if (pressed[2]) {
      randomSeed(micros() ^ now);
      streak = 0;
      state = STATE_RPS_WAIT;
      stateStartMs = now;
      tone(spkPin, 587, 70);
      dirty = true;
    }
  }

  if (dirty) {
    renderAll();
    dirty = false;
  }
}
