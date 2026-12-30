# Контекст проекта ESP32-S3 Pocket Console (FW v1.0)

- **Автор / Репо:** `Siviclegend/ESP-DOOM` (релиз `v1.0`, ветка `main`).
- **ОС и окружение:** Linux Mint, PlatformIO CLI (`pio run`, `pio run -t upload`, `pio run -t buildfs`).
- **Рабочие директории:**
  - `~/ESP32-S3-Pocket-Console` — основная рабочая папка с кодом.
  - `~/doom_final_backup` — полная зеркальная копия исходников.
  - `~/esp-doom-release` — бинарники (`bootloader.bin`, `partitions.bin`, `firmware.bin`, `littlefs.bin`, единый образ `ESP32-S3-Pocket-Console-v1.0-FULL.bin`).
- **Структура кода (`src/`):**
  - `Minimal.ino` — главный скетч (НЕ создавать `src/main.cpp`!). SD-карта на `20 MHz` FSPI для стабильности при работе Wi-Fi, возврат из DOOM через `g_doomQuitRequested`.
  - `Display.h` — драйвер `ST7735S` 160x128 (HSPI), фоновый опрос АЦП батареи на `Core 0` (`core0BatteryWorker`), бенчмарки и выбор WAD/PWAD.
  - `MiniGames.h` — лаунчер, 5 мини-игр, скринсейвер, `TV-B-GONE` (30 ТВ + 26 проекторов), `POWER GRAPH` и меню `SETTINGS` (15 пунктов).
  - `Achievements.h` — статистика игрока и 8 достижений в NVS (`SETTINGS -> TROPHIES`).
  - `SdManager.h` — `SETTINGS -> SD READER` с русским шрифтом UTF-8 5×7, просмотром `.txt`/`.bmp` (с дизерингом RGB565 и сохранением пропорций), удалением по `SELECT`, чанковым Base64 Wi-Fi загрузчиком (`ESP-DOOM-SD`, `192.168.4.1`, канал 1, 17 dBm) и HTTP-пейджером `/notify?title=...&text=...` (с анти-дублем 4 сек и логом `/notify.txt`).
  - `hw_conf.h` — пины (`LCD: 10,13,14,12,11,9`, `BTN: 4,5,6,7,15,16,18,17`, `AUDIO: 1`, `BAT_ADC: 2`, `SD FSPI: 38,39,40,41`, `IR: 8`).
- **Правила работы:**
  - Корпус консоли закрыт — аппаратные доработки с вскрытием не предлагать.
  - Wi-Fi и BLE отключены по умолчанию, включаются только внутри `SdManager::runWifiUploadPortal`.
  - Bash-скрипты давать короткими блоками.
