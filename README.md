<div align="center">

# 🎮 ESP32-S3 Pocket Console (DOOM + Retro Arcade + Benchmark)

**English** | [Русский](README.ru.md)

A DIY handheld gaming console powered by **ESP32-S3 (N16R8)** featuring an **ST7735S (160×128, 40 MHz SPI)** display, hardware PWM audio, built-in retro arcade games, and Li-Ion battery management.

</div>

> 🚧 **BETA RELEASE:** This project is currently in **beta testing**. If you encounter any bugs, hardware quirks, or compilation issues, please report them in the **[Issues](../../issues)** tab — feedback and pull requests are very welcome!

---

## ✨ Features

> ⚠️ **Note:** Multi-display profiles (`128x128`, `240x240`, `320x240`) in `SETTINGS` are **experimental** (only `160x128 ST7735` is verified on hardware).

- **DOOM 3D Engine & Renderer:** Zero-copy direct rendering from fast IRAM, WAD selector from internal flash or SD card (`[IN]` / `[SD]`), persistent savegames, and hardware PWM audio synthesis.
- **Hardware Tuning (`SETTINGS`):** Runtime display SPI clock selector (`80` / `40` / `27 MHz`), 3 CPU power profiles (`TURBO 240M`, `ECO 80/240`, `ULTRA ECO`), MicroSD bus toggle (`ON`/`OFF`), and experimental 4-screen profile switcher.
- **Launcher & Mini-Games:** 5 built-in arcade games with persistent NVS high scores, 5 UI color themes, screen rotation/inversion, and instant exit via `SELECT + START`.
- **Diagnostics & Power:** 4 built-in hardware stress tests and battery deep-discharge protection with automatic Deep Sleep below 3.30 V.
* **DOOM (3D FPS):**
  * Smooth **30 FPS** at native `160×128` resolution via SRAM DMA framebuffer.
  * Hardware timer-driven PWM audio (`11,025 Hz`).
  * Persistent savegames stored on internal flash (`LittleFS`).
  * Keyboard-free controls: `SELECT` cycles weapons (`1–7`), short-press `START` confirms (`ENTER`), hold `START` (`0.4s`) opens the pause menu.
* **Built-in Game Launcher (`POCKET CONSOLE`):**
  * **Street Racer**, **Tetris**, **Snake**, **Arkanoid**, and **Minesweeper**.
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

### Option A: Windows (VS Code + PlatformIO GUI)
1. Install **[Visual Studio Code](https://visualstudio.com)** and the **PlatformIO IDE** extension from the Extensions marketplace.
2. *(If the board is not detected in Device Manager)* Install the **CH340** or **CP2102** USB-to-UART driver (or use the native **USB** port on the ESP32-S3-DevKitC-1).
3. Download/clone this repository and open the project folder in VS Code (`File -> Open Folder...`).
4. Place your `doom1.wad` file (id Software Shareware WAD) into the `data/` folder.
5. Click the **Build** icon (✓) on the bottom status bar once so PlatformIO downloads `ESP-DOOM` and `GFX Library for Arduino`.
7. Disconnect the battery jumper, plug the ESP32-S3 into USB, and click:
   * **Upload** (`→` arrow on the bottom bar) to flash the firmware.
   * **PlatformIO Icon (Ant) -> Project Tasks -> esp32-s3-devkitc-1 -> Platform -> Upload Filesystem Image** to upload `doom1.wad` to LittleFS.

### Option B: Linux / macOS (CLI)
1. Place your `doom1.wad` file inside the `data/` folder.
3. Flash firmware and filesystem:
   ```bash
   pio run -t upload
   pio run -t uploadfs
   ```

---

## 🆕 Changelog (v0.6-beta — v0.7-beta)

### v0.8-beta — Live Power Graph, SD TXT Reader & System Telemetry
- **Live Power & CPU Graph (`BENCHMARK -> POWER GRAPH`):** Real-time scrolling battery voltage chart (`3.20 V – 4.25 V`) rendered via DMA framebuffer with live battery percentage, estimated runtime (`~Xh Ym`), CPU clock, die temperature, and free `SRAM` / `PSRAM`.
- **SD Card TXT Reader (`BENCHMARK -> TXT READER`):** Scans `.txt`, `.md`, and `.cfg` files from the MicroSD root with automatic 24-column line wrapping, line-by-line (`UP/DOWN`) and page-by-page (`LEFT/RIGHT`) scrolling, scrollbar, and instant `B` exit.
- **System Info Screen (`SETTINGS -> ABOUT CONSOLE`):** Dedicated hardware specification & live telemetry card displaying MCU clock, 16MB Flash / 8MB PSRAM layout, free memory, dual-bus SPI topology (`HSPI` + `FSPI`), temperature, and uptime.

### v0.75-beta — Dynamic PWM Backlight & 0.03 A Sleep Mode
- **6-Step PWM Backlight (`GPIO 9`):** Added `SETTINGS -> BRIGHT` (`OFF (0%)`, `20%`, `40%`, `60%`, `80%`, `100%`) driven by `1 kHz` hardware `LEDC` PWM (`GPIO_DRIVE_CAP_3`) with NVS persistence for active levels and `SELECT + UP` instant wake recovery from `0%`.
- **Ultra-Low Power Sleep Auto-Dimming (`0.03 A`):** Entering sleep smoothly fades the backlight down to `~7%` alongside the `80 MHz` CPU clock drop, cutting idle current draw from `0.03 A` down to **`0.03 A`**.
- **Low-Battery Eco Brightness Cap:** Automatically limits backlight output to `40%` when battery voltage drops below `3.45 V`.

### v0.7-beta — PWAD Mod Loader & Weapon Cycling
- **PWAD Mod Support (`-file`):** Automatic `IWAD` / `PWAD` header detection in `SELECT WAD` — custom mods and expansions (`chex2.wad`, `SIGIL.wad`, etc.) appear with a `PW:` badge.
- **Two-Step `BASE IWAD` Picker:** Selecting a `PW:` mod opens a filtered `BASE IWAD` selector (`chex.wad`, `doom.wad`, `doom2.wad`) with `B` button back navigation.
- **`SELECT` Weapon Cycle & `START` Menu:** `SELECT` cycles through weapon slots `1`–`7` per press; `START` toggles the pause menu and confirms selections.
- **Restored 133 FPS DMA Framebuffer:** Re-enabled `MALLOC_CAP_DMA | MALLOC_CAP_INTERNAL` framebuffer allocation (`4.67 MB/s` SPI bus throughput).

### v0.6-beta — Dual-Bus SPI & Full Commercial IWAD Streaming
- **Dual-Bus SPI (`HSPI` + `FSPI`):** Display runs exclusively on `HSPI` (`80 MHz OC`), while MicroSD uses `FSPI` (`20–40 MHz`), eliminating bus contention during SD reads.
- **Scrollable WAD Selector:** Theme-matched UI cards with scrollbar, file size display (`SD:` / `IN:` in MB), and `B` button exit to launcher.
- **Direct SD Streaming & 16MB Flash Layout:** Verified streaming for `DOOM.WAD`, `DOOM2.WAD`, `PLUTONIA.WAD`, `TNT.WAD` (12–15+ MB) with `3 MB` `app0` (`0x300000`) and `5 MB` `LittleFS` (`0x500000` at `0x310000`).
