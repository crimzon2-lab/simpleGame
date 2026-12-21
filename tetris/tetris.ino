#include <Arduino.h>
#include <Wire.h>

// ピン定義（青上・右手持ち）
const uint8_t ledPins[4] = {PIN_PA1, PIN_PA2, PIN_PA3, PIN_PA4};
const uint8_t btnPins[4] = {PIN_PA7, PIN_PA6, PIN_PA5, PIN_PB3}; // 0:黄(右), 1:緑(下), 2:赤(左), 3:青(上)
const uint8_t spkPin     = PIN_PB2;
constexpr uint8_t OLED_ADDR = 0x3C;

// 盤面：横10マス × 縦20行
uint16_t board[20];
uint8_t  pageBuf[128];

// 7種×4回転（PROGMEM）
const uint16_t TETROMINOS[7][4] PROGMEM = {
  {0x0F00, 0x2222, 0x00F0, 0x4444}, // I
  {0x0660, 0x0660, 0x0660, 0x0660}, // O
  {0x0E40, 0x4C40, 0x4E00, 0x4640}, // T
  {0x06C0, 0x8C40, 0x6C00, 0x4620}, // S
  {0x0C60, 0x2640, 0xC600, 0x2640}, // Z
  {0x8E00, 0x6440, 0x0E20, 0x44C0}, // J
  {0x2E00, 0x4460, 0x0E80, 0xC440}  // L
};

uint16_t getGlyph3x5(char c) {
  switch (c) {
    case 'T': return 0x7492; case 'E': return 0x79E7; case 'R': return 0x6B6D;
    case 'I': return 0x7497; case 'S': return 0x39CE; case 'P': return 0x6B64;
    case 'U': return 0x5B6F; case 'H': return 0x5BED; case 'K': return 0x5B6D;
    case 'Y': return 0x5B52; case 'N': return 0x7B6D; default:  return 0x0000;
  }
}

constexpr uint8_t STATE_TITLE      = 0;
constexpr uint8_t STATE_PLAY       = 1;
constexpr uint8_t STATE_CLEAR_ANIM = 2;
constexpr uint8_t STATE_OVER_ANIM  = 3;
constexpr uint8_t STATE_GAME_OVER  = 4;

uint8_t gameState = STATE_TITLE;
uint8_t bag[7]    = {0, 1, 2, 3, 4, 5, 6};
uint8_t bagIdx    = 7;

uint8_t curType = 0, nextType = 0, curRot = 0;
int8_t  curX    = 3, curY     = 0, ghostY = 0;
uint16_t fallInterval = 600;

unsigned long lastFallMs  = 0;
unsigned long lastBtnMs   = 0;
unsigned long animTimerMs = 0;

uint8_t  animStep     = 0;
uint32_t clearedMask  = 0;
uint8_t  clearedCount = 0;
uint8_t  overFillRow  = 19;

bool dirty       = true;
bool waitRelease = false;
bool prevBlue    = false;
bool prevGreen   = false;

uint8_t nextFromBag() {
  if (bagIdx >= 7) {
    for (int8_t i = 6; i > 0; i--) {
      uint8_t j = (uint8_t)random(0, i + 1);
      uint8_t tmp = bag[i];
      bag[i] = bag[j];
      bag[j] = tmp;
    }
    bagIdx = 0;
  }
  return bag[bagIdx++];
}

bool pieceHasBlock(uint8_t type, uint8_t rot, uint8_t c, uint8_t r) {
  uint16_t mask = pgm_read_word(&TETROMINOS[type][rot & 3]);
  return (mask & (0x8000U >> (r * 4 + c))) != 0;
}

bool cellOccupied(int8_t x, int8_t y) {
  if (x < 0 || x >= 10 || y >= 20) return true;
  if (y < 0) return false;
  return ((board[y] >> x) & 1) != 0;
}

bool canPlace(uint8_t type, uint8_t rot, int8_t px, int8_t py) {
  for (uint8_t r = 0; r < 4; r++) {
    for (uint8_t c = 0; c < 4; c++) {
      if (pieceHasBlock(type, rot, c, r)) {
        if (cellOccupied(px + (int8_t)c, py + (int8_t)r)) return false;
      }
    }
  }
  return true;
}

void updateGhostY() {
  ghostY = curY;
  while (canPlace(curType, curRot, curX, ghostY + 1)) {
    ghostY++;
  }
}

void spawnPiece(unsigned long now) {
  curType  = nextType;
  nextType = nextFromBag();
  curRot   = 0;
  curX     = 3;
  curY     = 0;
  if (!canPlace(curType, curRot, curX, curY)) {
    gameState   = STATE_OVER_ANIM;
    overFillRow = 19;
    animTimerMs = now;
    tone(spkPin, 180, 120);
  } else {
    updateGhostY();
  }
}

void startGame(unsigned long now) {
  for (uint8_t y = 0; y < 20; y++) board[y] = 0;
  bagIdx       = 7;
  fallInterval = 600;
  nextType     = nextFromBag();
  gameState    = STATE_PLAY;
  lastFallMs   = now;
  lastBtnMs    = now;
  spawnPiece(now);
  dirty = true;
  tone(spkPin, 660, 80);
}

void lockAndCheckLines(unsigned long now) {
  for (uint8_t r = 0; r < 4; r++) {
    for (uint8_t c = 0; c < 4; c++) {
      if (pieceHasBlock(curType, curRot, c, r)) {
        int8_t bx = curX + (int8_t)c;
        int8_t by = curY + (int8_t)r;
        if (bx >= 0 && bx < 10 && by >= 0 && by < 20) {
          board[by] |= (1U << bx);
        }
      }
    }
  }

  clearedMask  = 0;
  clearedCount = 0;
  for (uint8_t y = 0; y < 20; y++) {
    if ((board[y] & 0x03FFU) == 0x03FFU) {
      clearedMask |= (1UL << y);
      clearedCount++;
    }
  }

  if (clearedCount > 0) {
    gameState   = STATE_CLEAR_ANIM;
    animStep    = 0;
    animTimerMs = now;
    tone(spkPin, (clearedCount == 4) ? 1046 : 880, 65);
  } else {
    tone(spkPin, 220, 25);
    spawnPiece(now);
  }
}

void finishLineClear(unsigned long now) {
  for (int8_t y = 19; y >= 0; y--) {
    if ((board[y] & 0x03FFU) == 0x03FFU) {
      for (int8_t row = y; row > 0; row--) {
        board[row] = board[row - 1];
      }
      board[0] = 0;
      y++;
    }
  }
  if (fallInterval > 180) {
    uint16_t dec = (uint16_t)clearedCount * 15;
    fallInterval = (fallInterval > 180 + dec) ? (fallInterval - dec) : 180;
  }
  lastFallMs = now;
  spawnPiece(now);
}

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
  if (lx < 0 || lx >= 64 || ly < 0 || ly >= 128) return;
  uint8_t px = (uint8_t)(127 - ly);
  uint8_t py = (uint8_t)lx;
  if ((py >> 3) != page) return;
  uint8_t mask = 1 << (py & 7);
  if (on) pageBuf[px] |= mask;
  else    pageBuf[px] &= ~mask;
}

void drawChar3x5(uint8_t page, int16_t x, int16_t y, char ch, uint8_t scale) {
  uint16_t g = getGlyph3x5(ch);
  for (uint8_t r = 0; r < 5; r++) {
    for (uint8_t c = 0; c < 3; c++) {
      if ((g & (0x4000 >> (r * 3 + c))) != 0) {
        for (uint8_t sy = 0; sy < scale; sy++) {
          for (uint8_t sx = 0; sx < scale; sx++) {
            bufSetPixel(page, x + c * scale + sx, y + r * scale + sy, true);
          }
        }
      }
    }
  }
}

void drawText3x5(uint8_t page, int16_t x, int16_t y, const char* s, uint8_t scale) {
  while (*s) {
    drawChar3x5(page, x, y, *s++, scale);
    x += 4 * scale;
  }
}

// 1セル 5x5 = 4x4外枠 + 1px隙間
void drawCell4x4(uint8_t page, uint8_t gx, uint8_t gy) {
  uint8_t ox = 2 + gx * 5;
  uint8_t oy = 14 + gy * 5;
  for (uint8_t dy = 0; dy < 4; dy++) {
    for (uint8_t dx = 0; dx < 4; dx++) {
      bool on = (dx == 0 || dy == 0 || dx == 3 || dy == 3);
      bufSetPixel(page, ox + dx, oy + dy, on);
    }
  }
}

// ゴースト：中央 2x2 ドット
void drawCell4x4Ghost(uint8_t page, uint8_t gx, uint8_t gy) {
  uint8_t ox = 2 + gx * 5;
  uint8_t oy = 14 + gy * 5;
  bufSetPixel(page, ox + 1, oy + 1, true);
  bufSetPixel(page, ox + 2, oy + 1, true);
  bufSetPixel(page, ox + 1, oy + 2, true);
  bufSetPixel(page, ox + 2, oy + 2, true);
}

void renderOnePage(uint8_t page) {
  memset(pageBuf, 0, sizeof(pageBuf));
  uint8_t lxMin = page * 8;
  uint8_t lxMax = lxMin + 7;

  // 外枠（lx=0,52 / ly=12,114）
  for (uint8_t ly = 12; ly <= 114; ly++) {
    if (0 >= lxMin && 0 <= lxMax)   bufSetPixel(page, 0, ly, true);
    if (52 >= lxMin && 52 <= lxMax) bufSetPixel(page, 52, ly, true);
  }
  for (uint8_t lx = 0; lx <= 52; lx++) {
    if (lx >= lxMin && lx <= lxMax) {
      bufSetPixel(page, lx, 12, true);
      bufSetPixel(page, lx, 114, true);
    }
  }

  if (gameState == STATE_TITLE) {
    drawText3x5(page, 4, 34, "TETRIS", 2);
    drawText3x5(page, 10, 62, "PUSH", 2);
    drawText3x5(page, 14, 76, "KEY", 2);
    drawCell4x4(page, 3, 18);
    drawCell4x4(page, 4, 18);
    drawCell4x4(page, 5, 18);
    drawCell4x4(page, 4, 17);
  } else {
    for (uint8_t gx = 0; gx < 10; gx++) {
      uint8_t cellLxStart = 2 + gx * 5;
      uint8_t cellLxEnd   = cellLxStart + 3;
      if (cellLxEnd < lxMin || cellLxStart > lxMax) continue;

      for (uint8_t gy = 0; gy < 20; gy++) {
        bool clearingRow = (gameState == STATE_CLEAR_ANIM) && ((clearedMask & (1UL << gy)) != 0);
        if (clearingRow && ((animStep & 1) == 0)) continue;

        bool fixed  = ((board[gy] >> gx) & 1) != 0;
        bool active = false;
        bool ghost  = false;

        if (gameState == STATE_PLAY) {
          int8_t dc = (int8_t)gx - curX;
          int8_t dr = (int8_t)gy - curY;
          if (dc >= 0 && dc < 4 && dr >= 0 && dr < 4) {
            active = pieceHasBlock(curType, curRot, (uint8_t)dc, (uint8_t)dr);
          }
          int8_t gr = (int8_t)gy - ghostY;
          if (dc >= 0 && dc < 4 && gr >= 0 && gr < 4) {
            ghost = pieceHasBlock(curType, curRot, (uint8_t)dc, (uint8_t)gr);
          }
        }

        if (fixed || active) {
          drawCell4x4(page, gx, gy);
        } else if (ghost) {
          drawCell4x4Ghost(page, gx, gy);
        }
      }
    }

    // 右余白（lx=54..63）：ミニNEXT + 速度バー
    drawChar3x5(page, 57, 12, 'N', 1);
    for (uint8_t lx = 54; lx <= 63; lx++) {
      bufSetPixel(page, lx, 19, true);
      bufSetPixel(page, lx, 28, true);
    }
    for (uint8_t ly = 19; ly <= 28; ly++) {
      bufSetPixel(page, 54, ly, true);
      bufSetPixel(page, 63, ly, true);
    }
    for (uint8_t r = 0; r < 4; r++) {
      for (uint8_t c = 0; c < 4; c++) {
        if (pieceHasBlock(nextType, 0, c, r)) {
          uint8_t nx = 55 + c * 2;
          uint8_t ny = 20 + r * 2;
          bufSetPixel(page, nx, ny, true);
          bufSetPixel(page, nx + 1, ny, true);
          bufSetPixel(page, nx, ny + 1, true);
          bufSetPixel(page, nx + 1, ny + 1, true);
        }
      }
    }

    for (uint8_t ly = 74; ly <= 114; ly++) {
      bufSetPixel(page, 57, ly, true);
      bufSetPixel(page, 60, ly, true);
    }
    bufSetPixel(page, 58, 74, true);  bufSetPixel(page, 59, 74, true);
    bufSetPixel(page, 58, 114, true); bufSetPixel(page, 59, 114, true);
    uint8_t fillH = (uint8_t)(((uint32_t)(600 - fallInterval) * 38UL) / (600 - 180));
    for (uint8_t h = 0; h < fillH; h++) {
      bufSetPixel(page, 58, 113 - h, true);
      bufSetPixel(page, 59, 113 - h, true);
    }

    // ゲームオーバー小窓 + X印
    if (gameState == STATE_GAME_OVER) {
      for (uint8_t ly = 49; ly <= 77; ly++) {
        for (uint8_t lx = 13; lx <= 39; lx++) {
          bufSetPixel(page, lx, ly, false);
        }
      }
      for (uint8_t lx = 14; lx <= 38; lx++) {
        bufSetPixel(page, lx, 50, true);
        bufSetPixel(page, lx, 76, true);
      }
      for (uint8_t ly = 50; ly <= 76; ly++) {
        bufSetPixel(page, 14, ly, true);
        bufSetPixel(page, 38, ly, true);
      }
      for (uint8_t i = 0; i <= 18; i++) {
        bufSetPixel(page, 17 + i, 54 + i, true);
        bufSetPixel(page, 35 - i, 54 + i, true);
      }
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

  renderAll();
  dirty = false;
  tone(spkPin, 660, 80);
}

void loop() {
  unsigned long now = millis();

  bool btnYellow = (digitalRead(btnPins[0]) == LOW);
  bool btnGreen  = (digitalRead(btnPins[1]) == LOW);
  bool btnRed    = (digitalRead(btnPins[2]) == LOW);
  bool btnBlue   = (digitalRead(btnPins[3]) == LOW);
  bool anyBtn    = btnYellow || btnGreen || btnRed || btnBlue;

  // LED演出
  bool ledOn[4] = {btnYellow, btnGreen, btnRed, btnBlue};
  if (gameState == STATE_TITLE) {
    ledOn[(now / 220) % 4] = true;
  } else if (gameState == STATE_CLEAR_ANIM) {
    bool flash = ((animStep & 1) == 0);
    for (uint8_t i = 0; i < 4; i++) ledOn[i] = flash;
  } else if (gameState == STATE_GAME_OVER) {
    bool flash = ((now / 350) % 2) == 0;
    ledOn[0] = flash;
    ledOn[2] = flash;
  }
  for (uint8_t i = 0; i < 4; i++) {
    digitalWrite(ledPins[i], ledOn[i] ? HIGH : LOW);
  }

  if (gameState == STATE_TITLE) {
    if (waitRelease) {
      if (!anyBtn) waitRelease = false;
    } else if (anyBtn) {
      waitRelease = true;
      randomSeed(micros() ^ now);
      startGame(now);
    }
  } else if (gameState == STATE_PLAY) {
    if (waitRelease) {
      if (!anyBtn) waitRelease = false;
    } else {
      if (btnBlue && !prevBlue) {
        uint8_t nextRot = (curRot + 1) & 3;
        static const int8_t kicks[5] = {0, -1, 1, -2, 2};
        uint8_t kickCount = (curType == 0) ? 5 : 3;
        for (uint8_t i = 0; i < kickCount; i++) {
          if (canPlace(curType, nextRot, curX + kicks[i], curY)) {
            curRot = nextRot;
            curX += kicks[i];
            updateGhostY();
            dirty = true;
            tone(spkPin, 784, 25);
            break;
          }
        }
      }

      if (btnGreen && !prevGreen) {
        if (canPlace(curType, curRot, curX, curY + 1)) {
          curY++;
          lastFallMs = now;
          dirty = true;
        }
      }

      if (now - lastBtnMs >= 110) {
        bool moved = false;
        if (btnRed && canPlace(curType, curRot, curX - 1, curY)) {
          curX--;
          moved = true;
          tone(spkPin, 523, 20);
        }
        if (btnYellow && canPlace(curType, curRot, curX + 1, curY)) {
          curX++;
          moved = true;
          tone(spkPin, 587, 20);
        }
        if (moved) {
          updateGhostY();
          lastBtnMs = now;
          dirty = true;
        }
      }
    }

    prevBlue  = btnBlue;
    prevGreen = btnGreen;

    uint16_t activeInterval = btnGreen ? 75 : fallInterval;
    if (now - lastFallMs >= activeInterval) {
      lastFallMs = now;
      if (canPlace(curType, curRot, curX, curY + 1)) {
        curY++;
      } else {
        lockAndCheckLines(now);
      }
      dirty = true;
    }
  } else if (gameState == STATE_CLEAR_ANIM) {
    if (now - animTimerMs >= 75) {
      animTimerMs = now;
      animStep++;
      if (animStep == 1 && clearedCount >= 2) tone(spkPin, 1046, 65);
      if (animStep == 2 && clearedCount >= 3) tone(spkPin, 1318, 70);
      if (animStep == 3 && clearedCount == 4) tone(spkPin, 1568, 120);
      if (animStep >= 4) {
        gameState = STATE_PLAY;
        finishLineClear(now);
      }
      dirty = true;
    }
  } else if (gameState == STATE_OVER_ANIM) {
    if (now - animTimerMs >= 26) {
      animTimerMs = now;
      board[overFillRow] = 0x03FFU;
      if (overFillRow == 0) {
        gameState   = STATE_GAME_OVER;
        waitRelease = true;
        tone(spkPin, 150, 320);
      } else {
        overFillRow--;
      }
      dirty = true;
    }
  } else if (gameState == STATE_GAME_OVER) {
    if (waitRelease) {
      if (!anyBtn) waitRelease = false;
    } else if (anyBtn) {
      waitRelease = true;
      randomSeed(micros() ^ now);
      startGame(now);
    }
  }

  if (dirty) {
    renderAll();
    dirty = false;
  }
}
