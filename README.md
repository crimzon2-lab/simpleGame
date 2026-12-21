# simpleGame

ATtiny1604 + 128×64 OLED（SSD1306 / I2C `0x3C`）+ 4色ボタン + 4色LED + スピーカー向けのミニゲーム集と、ブラウザで動かせるシミュレーターです。

## ハードウェア構成（megaTinyCore / ATtiny1604）

| 用途 | ポート名 | Arduinoピン番号 | 備考 |
| :--- | :--- | :--- | :--- |
| LED 1（黄） | `PIN_PA1` | 1 | 発光制御 |
| LED 2（緑） | `PIN_PA2` | 2 | 発光制御 |
| LED 3（赤） | `PIN_PA3` | 3 | 発光制御 |
| LED 4（青） | `PIN_PA4` | 4 | 発光制御 |
| Button 3（上・赤） | `PIN_PA5` | 5 | `INPUT_PULLUP`（押すと `LOW`） |
| Button 2（左・緑） | `PIN_PA6` | 6 | `INPUT_PULLUP`（押すと `LOW`） |
| Button 1（下・黄） | `PIN_PA7` | 7 | `INPUT_PULLUP`（押すと `LOW`） |
| Button 4（右・青） | `PIN_PB3` | 10 | `INPUT_PULLUP`（押すと `LOW`） |
| スピーカー | `PIN_PB2` | 9 | `tone()` 出力 |
| OLED SDA / SCL | `PIN_PB0` / `PIN_PB1` | 8 / 11 | I2C アドレス `0x3C` |
| UPDI | `PIN_PA0` | 0 | 書き込み用 |

## 収録ゲーム

### 1. テトリス（`tetris/`）
- **コード**: [`tetris/tetris.ino`](./tetris/tetris.ino)
- **シミュレーター**: [`tetris/simulator.html`](./tetris/simulator.html)
- **画面向き**: 青を上にした縦長（64×128 / 右手持ち）
- **主な仕様**:
  - 電源ON時は `TETRIS / PUSH KEY` で待機（キー入力で開始＆乱数シード初期化）
  - 1マス `5×5`（`4×4` 外枠＋`1px`隙間）、右余白にミニNEXT（`2×2` ドット）＆速度バー
  - 7種1巡（7-bag）ツモ、ゴースト表示（中央 `2×2` ドット）、簡易壁蹴り
  - ライン消去点滅アニメ（消去数に応じた音・LEDフラッシュ）
  - ゲームオーバー時：下からブロックで埋まった後に中央窓＋X印

### 2. じゃんけん＆あっち向いてホイ（`janken/`）
- **コード**: [`janken/janken.ino`](./janken/janken.ino)
- **シミュレーター**: [`janken/simulator.html`](./janken/simulator.html)
- **画面向き**: 横長（128×64 / 青が右・画面の下に4ボタン）
- **操作**:
  - **赤（↑）**: スタート／再スタート（あっち向いてホイ中は「上」）
  - **緑（←）**: グー（あっち向いてホイ中は「左」）
  - **黄（↓）**: チョキ（あっち向いてホイ中は「下」）
  - **青（→）**: パー（あっち向いてホイ中は「右」）
- **主な仕様**:
  - 必要なカタカナ38文字のみを `PROGMEM` に格納し、ATtiny1604（SRAM 1KB）上で日本語表示を実現
  - 連勝数・自己ベスト記録を画面表示し、最高記録を `EEPROM` に保存

## 使い方

1. **ブラウザで試す**: [`index.html`](./index.html) または各 `simulator.html` をブラウザで開きます（GitHub Pages を有効にすればそのままWeb上で遊べます）。
2. **実機へ書き込む**: `tetris/tetris.ino` または `janken/janken.ino` の中身を [15sat.jp/compiler](https://15sat.jp/compiler/) に貼り付けてコンパイル・UPDI書き込みしてください。
