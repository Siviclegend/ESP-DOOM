<div align="center">

# 🎮 ESP32-S3 Pocket Console (DOOM + Retro Arcade + Benchmark)

**Русский** | [English](#english)

Карманная игровая консоль на базе **ESP32-S3 (N16R8)** с дисплеем **ST7735S (160×128, SPI 40 МГц)**, аппаратным ШИМ-звуком, встроенными ретро-аркадами и автономным питанием от Li-Ion аккумулятора.

</div>

---

## ✨ Возможности прошивки
* **DOOM (3D FPS):**
  * Стабильные **30 FPS** в полном разрешении `160×128` через буфер DMA в быстрой SRAM.
  * Аппаратный ШИМ-звук (`11 025 Гц`) на выделенном таймере.
  * Сохранение прогресса во внутреннюю флеш-память (`LittleFS`).
  * Управление без клавиатуры: `SELECT` мгновенно листает оружие (`1–7`), короткое нажатие `START` подтверждает выбор (`ENTER`), удержание `START` (`0.4 с`) открывает меню паузы.
* **Встроенный игровой лаунчер (`POCKET CONSOLE`):**
  * **Street Racer** (гонки), **Tetris**, **Snake**, **Arkanoid**.
  * Энергонезависимое сохранение рекордов (`HI`) в память `NVS (Preferences)`.
  * Автоматическое снижение частоты CPU до **80 МГц** в меню и аркадах (и отключение Wi-Fi/BT) для максимальной автономности.
* **Сервисное меню (`BENCHMARK`):**
  * `HW BENCHMARK`: замер скорости шины SPI (`FPS` и `МБ/с`), пропускной способности `PSRAM`, свободной `SRAM`, объёма `LittleFS`, температуры кристалла, напряжения АКБ с просадкой под нагрузкой (`V-DROP`) и аптайма.
  * `PAD & AUDIO`: интерактивный тестер всех 8 кнопок, звукового тракта и вольтметр батареи.
  * `FURMARK 3D`: двухъядерный 3D-рендер вращающегося тора с Z-буфером под 100% нагрузкой на `240 МГц`.
  * `SOUND DEMO`: чиптюн-синтезатор (*DOOM E1M1* и *Tetris Theme*) с 12-полосным спектральным эквалайзером.
* **Контроль и защита батареи:**
  * Живой индикатор заряда в правом верхнем углу и автоматический переход в `Deep Sleep` при разряде ниже `3.30 В`.

---

## 🛠️ Список деталей (BOM)
1. **Микроконтроллер:** `ESP32-S3-DevKitC-1` в версии **N16R8** (16 МБ Flash + 8 МБ Octal PSRAM).
2. **Дисплей:** TFT **1.8" `ST7735S` (`160×128`, SPI)**, питание 3.3 В.
3. **Питание и зарядка:** 1–2 плоских Li-Ion элемента `3.7 В` в параллель + модуль зарядки **`TP4056` (Type-C)** с защитой + перемычка/выключатель на разрыв плюса АКБ.
4. **Делитель вольтметра АКБ:** 2 резистора по **`10 кОм`** (желательно 1%) + опционально керамический конденсатор `0.1 мкФ` (`100 нФ`) на `GND`.
5. **Звуковой тракт:** динамик `8 Ом / 0.5–1 Вт` + NPN-транзистор **`S8050` (`J3Y`)** или `2N2222` + резистор **`1 кОм`** в базу.
6. **Управление:** **8 тактовых кнопок** (`6×6×5 мм`), макетная плата и монтажный провод.

---

## 📌 Распиновка (Pinout)

### 1. Дисплей ST7735S (SPI 40 МГц)

| Контакт дисплея | GPIO ESP32-S3 | Назначение |
| :--- | :--- | :--- |
| `VCC` / `LED` | `3.3V` | Питание логики и подсветки |
| `GND` | `GND` | Общий провод |
| `CS` | `GPIO 10` | SPI Chip Select |
| `MOSI` (`SDA`) | `GPIO 11` | SPI Data (MOSI) |
| `SCK` (`SCL`) | `GPIO 12` | SPI Clock (40 МГц) |
| `DC` (`A0`) | `GPIO 13` | Data / Command |
| `RST` | `GPIO 14` | Аппаратный сброс (Reset) |

### 2. Кнопки управления (все замыкаются на `GND`)

| Кнопка | GPIO ESP32-S3 | Действие в DOOM | Действие в меню / аркадах |
| :--- | :--- | :--- | :--- |
| `UP` | `GPIO 4` | Вперёд | Вверх |
| `DOWN` | `GPIO 5` | Назад | Вниз |
| `LEFT` | `GPIO 6` | Поворот влево | Влево |
| `RIGHT` | `GPIO 7` | Поворот вправо | Вправо |
| `A` | `GPIO 15` | Огонь (`FIRE`) | Выбор / Поворот / Старт |
| `B` | `GPIO 16` | Действие / Открыть дверь (`USE`) | Назад / Выход из теста |
| `SELECT` | `GPIO 17` | Смена оружия (`1–7`) | Удерживать с `START` для выхода |
| `START` | `GPIO 18` | Коротко: `ENTER` / Удерживать 0.4с: Меню | Выбор / Выход (`SELECT + START`) |

### 3. Звук, питание и измерение батареи

| Узел | Компонент / Линия | GPIO ESP32-S3 | Примечание |
| :--- | :--- | :--- | :--- |
| **Звук (PWM)** | База `S8050` (`J3Y`) | `GPIO 1` | Через резистор `1 кОм` (эмиттер на `GND`, коллектор через динамик на `3.3V`) |
| **Вольтметр АКБ** | Делитель напряжения | `GPIO 2` | Средняя точка между `10 кОм` (к `BAT+`) и `10 кОм` (к `GND`) |
| **MicroSD** *(опц.)* | Слот MicroSD (3.3V) | `38, 39, 40, 41` | `CS=38`, `MOSI=39`, `SCK=40`, `MISO=41` (свободная шина HSPI) |

> ⚠️ **Важно:** при подключении USB-кабеля для прошивки обязательно размыкайте перемычку/выключатель аккумулятора, чтобы не подавать встречное питание на `TP4056` и батарею.

---

## 🚀 Сборка и прошивка (PlatformIO)
1. Поместите ваш файл `doom1.wad` (Shareware WAD от id Software) в папку `data/`.
2. Установите зависимости через PlatformIO (библиотеки `ESP-DOOM` и `GFX Library for Arduino`) и скопируйте пропатченный `patches/DoomGlue.cpp` в `.pio/libdeps/esp32-s3-devkitc-1/ESP-DOOM/src/`.
3. Прошейте прошивку и файловую систему:
   ```bash
   pio run -t upload
   pio run -t uploadfs
   ```

---
---

<a name="english"></a>
<div align="center">

# 🎮 ESP32-S3 Pocket Console (DOOM + Retro Arcade + Benchmark)

[Русский](#-esp32-s3-pocket-console-doom--retro-arcade--benchmark) | **English**

A DIY handheld gaming console powered by **ESP32-S3 (N16R8)** featuring an **ST7735S (160×128, 40 MHz SPI)** display, hardware PWM audio, built-in retro arcade games, and Li-Ion battery management.

</div>

---

## ✨ Features
* **DOOM (3D FPS):**
  * Smooth **30 FPS** at native `160×128` resolution via SRAM DMA framebuffer.
  * Hardware timer-driven PWM audio (`11,025 Hz`).
  * Persistent savegames stored on internal flash (`LittleFS`).
  * Keyboard-free controls: `SELECT` cycles weapons (`1–7`), short-press `START` confirms (`ENTER`), hold `START` (`0.4s`) opens the pause menu.
* **Built-in Game Launcher (`POCKET CONSOLE`):**
  * **Street Racer**, **Tetris**, **Snake**, and **Arkanoid**.
  * Non-volatile high scores (`HI`) saved in `NVS (Preferences)`.
  * Dynamic CPU downclocking to **80 MHz** in launcher & arcade games (with Wi-Fi/BT disabled) to extend battery life.
* **Hardware Diagnostic & Stress Suite (`BENCHMARK`):**
  * `HW BENCHMARK`: measures SPI bus throughput (`FPS` & `MB/s`), `PSRAM` bandwidth, free `SRAM`, `LittleFS` storage usage, die temperature, battery voltage with load drop (`V-DROP`), and uptime.
  * `PAD & AUDIO`: interactive tester for all 8 buttons, PWM speaker output, and live battery voltmeter.
  * `FURMARK 3D`: dual-core 3D spinning torus renderer with Z-buffer pushing both cores at `240 MHz`.
  * `SOUND DEMO`: chiptune player (*DOOM E1M1* & *Tetris Theme*) with a 12-band real-time spectrum analyzer.
* **Battery Protection:**
  * Live battery percentage HUD in the top-right corner and automatic `Deep Sleep` cutoff below `3.30 V`.

---

## 🛠️ Bill of Materials (BOM)
1. **Microcontroller:** `ESP32-S3-DevKitC-1` **N16R8** variant (16 MB Flash + 8 MB Octal PSRAM).
2. **Display:** **1.8" `ST7735S` (`160×128`, SPI)** TFT LCD module (3.3 V logic).
3. **Power & Charging:** 1–2 flat `3.7 V` Li-Ion cells in parallel + **`TP4056` (USB-C)** charger board with protection + physical jumper/switch on battery `+`.
4. **Battery Voltage Divider:** Two **`10 kΩ`** resistors (1% tolerance recommended) + optional `0.1 µF` (`100 nF`) ceramic decoupling capacitor to `GND`.
5. **Audio Amplifier:** Miniature `8 Ω / 0.5–1 W` speaker + NPN transistor **`S8050` (`J3Y`)** or `2N2222` + **`1 kΩ`** base resistor.
6. **Controls & Prototyping:** **8 tactile pushbuttons** (`6×6×5 mm`), perfboard, and hookup wire.

---

## 📌 Pinout

### 1. ST7735S Display (40 MHz SPI)

| Display Pin | ESP32-S3 GPIO | Function |
| :--- | :--- | :--- |
| `VCC` / `LED` | `3.3V` | Logic & Backlight Power |
| `GND` | `GND` | Ground |
| `CS` | `GPIO 10` | SPI Chip Select |
| `MOSI` (`SDA`) | `GPIO 11` | SPI Data (MOSI) |
| `SCK` (`SCL`) | `GPIO 12` | SPI Clock (40 MHz) |
| `DC` (`A0`) | `GPIO 13` | Data / Command |
| `RST` | `GPIO 14` | Hardware Reset |

### 2. Control Buttons (Active LOW to `GND`)

| Button | ESP32-S3 GPIO | Action in DOOM | Action in Launcher / Arcade |
| :--- | :--- | :--- | :--- |
| `UP` | `GPIO 4` | Move Forward | Up |
| `DOWN` | `GPIO 5` | Move Backward | Down |
| `LEFT` | `GPIO 6` | Turn Left | Left |
| `RIGHT` | `GPIO 7` | Turn Right | Right |
| `A` | `GPIO 15` | Fire Weapon | Select / Rotate / Launch |
| `B` | `GPIO 16` | Use / Open Door | Back / Exit Benchmark |
| `SELECT` | `GPIO 17` | Cycle Weapons (`1–7`) | Hold with `START` to exit game |
| `START` | `GPIO 18` | Short: `ENTER` / Hold 0.4s: Menu | Confirm / Exit (`SELECT + START`) |

### 3. Audio, Power & Battery Sensing

| Subsystem | Component / Line | ESP32-S3 GPIO | Notes |
| :--- | :--- | :--- | :--- |
| **Audio (PWM)** | `S8050` (`J3Y`) Base | `GPIO 1` | Via `1 kΩ` resistor (Emitter to `GND`, Collector via speaker to `3.3V`) |
| **Battery ADC** | Voltage Divider | `GPIO 2` | Midpoint between `10 kΩ` (to `BAT+`) and `10 kΩ` (to `GND`) |
| **MicroSD** *(opt.)* | MicroSD Slot (3.3V) | `38, 39, 40, 41` | `CS=38`, `MOSI=39`, `SCK=40`, `MISO=41` (dedicated HSPI bus) |

> ⚠️ **Safety Warning:** Always disconnect the battery jumper/switch before plugging in the USB cable for flashing to prevent reverse current into the `TP4056` and Li-Ion cell.

---

## 🚀 Build & Flash (PlatformIO)
1. Place your `doom1.wad` file (id Software Shareware WAD) inside the `data/` folder.
2. Install dependencies via PlatformIO (`ESP-DOOM` and `GFX Library for Arduino`) and copy the patched `patches/DoomGlue.cpp` into `.pio/libdeps/esp32-s3-devkitc-1/ESP-DOOM/src/`.
3. Upload firmware and filesystem image:
   ```bash
   pio run -t upload
   pio run -t uploadfs
   ```
