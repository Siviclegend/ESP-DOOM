# Контекст проекта ESP32-S3 Pocket Console (Clean Base v1.0)

- **Репозиторий и ветка:** `Siviclegend/ESP-DOOM` (`main`, тег `v1.0` — чистая стабильная база для GitHub).
- **Окружение:** Linux Mint, PlatformIO CLI (`espressif32@8.0.0`, `arduino`, `board = esp32-s3-devkitc-1`, 16MB Flash DIO + 8MB Octal PSRAM OPI).
- **Структура файлов:**
  - `platformio.ini` — флаги `-O3`, `160x128`, `DOOM_MUSIC_SYNTH`, библиотеки `IRremoteESP8266`, `GFX Library for Arduino@1.6.5`, `ESP-DOOM` + скрипт `pre:apply_patch.py`.
  - `partitions.csv` — `nvs` (`0x9000`), `otadata` (`0xe000`), `app0` 3MB (`0x10000`), `spiffs`/LittleFS 5MB (`0x310000`), `coredump` (`0xFF0000`).
  - `apply_patch.py` — авто-применение патчей из `patches/` (`DoomGlue.cpp`, `DoomGlue.h`, `i_system.c`, `m_menu.c`) в библиотеку `ESP-DOOM` перед сборкой.
  - `patches/DoomGlue.cpp` — LUT-масштабирование `320x200` -> `160x128` в RGB565, опрос кнопок (`START` = ESC/ENTER, `SELECT` = переключение слотов оружия `'1'..'7'`).
  - `patches/i_system.c` — интеграция `I_Quit` через флаг `g_doomQuitRequested` для мягкого возврата в меню без перезагрузки платы.
  - `patches/m_menu.c` — быстрое сохранение в слот без ввода имени с клавиатуры (`"CONSOLE SAVE"`).
  - `src/Minimal.ino` — главный скетч (НЕ создавать `src/main.cpp`!), `TimerPwmAudioOutput` (62.5 кГц PWM), SD-карта на 20 МГц (`FSPI`), полный отказ от Wi-Fi/BLE при загрузке (`WIFI_OFF`, `btStop()`).
  - `src/hw_conf.h` — распиновка (`LCD: 10,13,14,12,11,9`, `BTN: 4,5,6,7,15,16,18,17`, `AUDIO: 1`, `BAT_ADC: 2`, `SD FSPI: 38,39,40,41`, `IR: 8`).
  - `src/Display.h` — драйвер `ST7735S` 160x128 (HSPI), фоновый воркер батареи на `Core 0` (`core0BatteryWorker`), бенчмарки (`runFpsBenchmark`, `runHardwareTest`, `runFurmarkTest` на 2 ядрах, `runSoundDemo`) и выбор `IWAD` + `PWAD`.
  - `src/MiniGames.h` — лаунчер-карусель (8 пунктов), 5 мини-игр (*Racer*, *Tetris*, *Snake*, *Arkanoid*, *Minesweeper*), скринсейвер (`80 MHz`), `TV-B-GONE` (30 ТВ + 26 проекторов), `POWER GRAPH`, `TXT READER` и меню `SETTINGS` (15 пунктов).
  - `src/SdManager.h` — `SETTINGS -> SD READER` с русским шрифтом UTF-8 5×7, просмотром `.bmp` (дизеринг Байера), читалкой текстов до 64 КБ в PSRAM, удалением по `SELECT` и чанковым Base64 Wi-Fi загрузчиком (`ESP-DOOM-SD`, `192.168.4.1`, `/upload_b64` + `/upload`).
  - `src/Achievements.h` — статистика игрока и 8 достижений в NVS (`SETTINGS -> TROPHIES`).
- **Правила работы:**
  - Корпус консоли закрыт — аппаратные доработки с вскрытием не предлагать.
  - Все изменения выдавать готовыми однострочниками для терминала без ручной правки кода пользователем.
