#include <Preferences.h>
#include <SD.h>
#include <LittleFS.h>
#include <vector>
#include <FS.h>
#pragma once

#include <Arduino_GFX_Library.h>
#include <string.h>
#include <IDoomDisplay.h>
#include "hw_conf.h"


class Display : public IDoomDisplay
{
    uint8_t _scrMode = 0;
    void presentBuffer(const uint16_t* buf) {
        if (!_gfx || !buf) return;
        if (_scrMode == 0) {
            _gfx->draw16bitRGBBitmap(0, 0, buf, DOOM_PANEL_W, DOOM_PANEL_H);
            return;
        }
        int dstW = (_scrMode == 1) ? 128 : ((_scrMode == 2) ? 240 : 320);
        int dstH = (_scrMode == 1) ? 128 : ((_scrMode == 2) ? 240 : 240);
        static uint16_t lineBuf[320];
        for (int dy = 0; dy < dstH; dy++) {
            int sy = (dy * DOOM_PANEL_H) / dstH;
            const uint16_t* srcRow = buf + sy * DOOM_PANEL_W;
            for (int dx = 0; dx < dstW; dx++) {
                int sx = (dx * DOOM_PANEL_W) / dstW;
                lineBuf[dx] = srcRow[sx];
            }
            _gfx->draw16bitRGBBitmap(0, dy, lineBuf, dstW, 1);
        }
    }

    volatile int _cachedBatPct = 100;
    volatile float _cachedBatVolts = 4.10f;
    TaskHandle_t _batTaskHandle = nullptr;

    static void core0BatteryWorker(void* param)
    {
        Display* self = (Display*)param;
        int strikes = 0;
        while (true)
        {
            uint32_t mvSum = 0;
            for (int i = 0; i < 8; i++) mvSum += analogReadMilliVolts(DOOM_PIN_BAT_ADC);
            float vBat = (mvSum / 8.0f) * 2.039f / 1000.0f;

            int pct = (int)((vBat - 3.40f) * 100.0f / (4.18f - 3.40f));
            if (pct < 0) pct = 0;
            if (pct > 100) pct = 100;

            self->_cachedBatVolts = vBat;
            self->_cachedBatPct = pct;

            if (vBat > 2.5f && vBat < 3.45f && self->_curPwm > 88) {
                self->writeBacklightPwm(88);
            }

            if (vBat > 1.50f && vBat < 3.30f) {
                strikes++;
                if (strikes >= 2) {
                    if (self->_gfx) {
                        self->_gfx->fillScreen(0x0000);
                        self->_gfx->setTextColor(0xF800);
                        self->_gfx->setTextSize(1);
                        self->_gfx->setCursor(18, 52);
                        self->_gfx->printf("LOW BATTERY: %.2fV", vBat);
                        self->_gfx->setTextColor(0xFFFF);
                        self->_gfx->setCursor(22, 68);
                        self->_gfx->print("POWER OFF (SLEEP)");
                    }
                    delay(2500);
                    if (DOOM_PIN_LCD_BLK >= 0) digitalWrite(DOOM_PIN_LCD_BLK, LOW);
                    esp_deep_sleep_start();
                }
            } else {
                strikes = 0;
            }
            vTaskDelay(pdMS_TO_TICKS(2000));
        }
    }

public:
    bool begin() override
    {
        if (DOOM_PIN_LCD_BLK >= 0)
        {
            ledcAttach(DOOM_PIN_LCD_BLK, 1000, 8);
            Preferences bp;
            bp.begin("sys_cfg", true);
            _blId = bp.getUChar("bl_id", 4) % 5;
            bp.end();
            applyBacklightImmediate(); gpio_set_drive_capability((gpio_num_t)DOOM_PIN_LCD_BLK, GPIO_DRIVE_CAP_3);
        }

        analogReadResolution(12);
        analogSetPinAttenuation(DOOM_PIN_BAT_ADC, ADC_11db);

        _bus = new Arduino_ESP32SPI(
            DOOM_PIN_LCD_DC,
            DOOM_PIN_LCD_CS,
            DOOM_PIN_LCD_SCK,
            DOOM_PIN_LCD_MOSI,
            -1, HSPI);

        Preferences sp;
        sp.begin("sys_cfg", true);
        _scrMode = sp.getUChar("scr_id", 0) % 4;
        uint8_t spiId = sp.getUChar("spi_id", 1) % 3;
        sp.end();
        uint32_t spiFreq = (spiId == 0) ? 80000000 : ((spiId == 1) ? 40000000 : 26666667);

        if (_scrMode == 0) {
            _gfx = new Arduino_ST7735(_bus, DOOM_PIN_LCD_RST, 3, false, 128, 160, 0, 0, 0, 0, false);
        } else if (_scrMode == 1) {
            _gfx = new Arduino_ST7735(_bus, DOOM_PIN_LCD_RST, 0, false, 128, 128, 0, 0, 0, 0, false);
        } else if (_scrMode == 2) {
            _gfx = new Arduino_ST7789(_bus, DOOM_PIN_LCD_RST, 0, true, 240, 240, 0, 0, 0, 0);
        } else {
            _gfx = new Arduino_ILI9341(_bus, DOOM_PIN_LCD_RST, 1, false);
        }

        if (!_gfx->begin(spiFreq))
            return false;

        _gfx->invertDisplay(_scrMode == 2);
        applyDisplaySettings();
        _gfx->fillScreen(0x0000);

        _fb = (uint16_t *)heap_caps_malloc(DOOM_PANEL_W * DOOM_PANEL_H * sizeof(uint16_t), MALLOC_CAP_DMA | MALLOC_CAP_INTERNAL);
        if (!_fb)
            _fb = (uint16_t *)heap_caps_malloc(DOOM_PANEL_W * DOOM_PANEL_H * sizeof(uint16_t), MALLOC_CAP_DMA | MALLOC_CAP_INTERNAL);

        memset(_fb, 0, DOOM_PANEL_W * DOOM_PANEL_H * sizeof(uint16_t));
        if (_fb && !_batTaskHandle) xTaskCreatePinnedToCore(core0BatteryWorker, "bat_c0", 2048, this, 1, &_batTaskHandle, 0);
        return _fb != nullptr;
    }

    void beginFrame() override {}

    void writeRow(int x, int y, const uint16_t* rgb565, int count) override
    {
        memcpy(_fb + y * DOOM_PANEL_W + x, rgb565, count * sizeof(uint16_t));
    }

    void endFrame() override
    {
        static uint32_t frames = 0;
        static uint32_t lastFpsMs = 0;
        static int fps = 0;

        frames++;
        uint32_t now = millis();
        if (now - lastFpsMs >= 1000)
        {
            fps = frames;
            frames = 0;
            lastFpsMs = now;
        }

        drawFpsToBuffer(fps);
        drawBatToBuffer(_cachedBatPct);
        if (_scrMode == 0) { _gfx->draw16bitRGBBitmap(0, 0, _fb, DOOM_PANEL_W, DOOM_PANEL_H); }
        else presentBuffer(_fb);
    }

    void IRAM_ATTR runFpsBenchmark(bool returnToMenu = false)
    {
        if (!_gfx || !_fb) return;

        uint32_t mvIdleSum = 0;
        for (int i = 0; i < 8; i++) mvIdleSum += analogReadMilliVolts(DOOM_PIN_BAT_ADC);
        float vIdle = (mvIdleSum / 8.0f) * 2.039f / 1000.0f;

        float psramMbSec = 0.0f;
        const size_t testBytes = 512 * 1024;
        uint8_t* pBuf = (uint8_t*)ps_malloc(testBytes);
        if (pBuf)
        {
            uint32_t t0 = micros();
            memset(pBuf, 0xAA, testBytes);
            volatile uint32_t checksum = 0;
            uint32_t* p32 = (uint32_t*)pBuf;
            for (size_t i = 0; i < testBytes / 4; i++) checksum += p32[i];
            uint32_t dt = micros() - t0;
            if (dt > 0) psramMbSec = (testBytes * 2.039f * 1000000.0f) / (dt * 1024.0f * 1024.0f);
            free(pBuf);
        }

        uint32_t startMs = millis();
        uint32_t secStart = startMs;
        uint32_t totalFrames = 0;
        uint32_t secFrames = 0;
        int minFps = 9999;

        while (millis() - startMs < 5000)
        {
            uint32_t* fb32 = (uint32_t*)_fb;
            uint32_t base32 = ((uint32_t)((totalFrames * 7) & 0xFFFF) * 0x00010001UL) ^ 0x00020000UL;
            for (int y = 0; y < DOOM_PANEL_H; y++)
            {
                uint32_t row32 = base32 ^ ((uint32_t)(y << 5) * 0x00010001UL);
                uint32_t* line = fb32 + y * (DOOM_PANEL_W >> 1);
                for (int x2 = 0; x2 < (DOOM_PANEL_W >> 1); x2++)
                    line[x2] = row32 + (x2 * 0x00040004UL);
            }

            _gfx->draw16bitRGBBitmap(0, 0, _fb, DOOM_PANEL_W, DOOM_PANEL_H);
            totalFrames++;
            secFrames++;

            uint32_t now = millis();
            if (now - secStart >= 1000)
            {
                if ((int)secFrames < minFps) minFps = secFrames;
                secFrames = 0;
                secStart = now;
            }
        }

        uint32_t elapsed = millis() - startMs;
        float avgFps = (totalFrames * 1000.0f) / (elapsed > 0 ? elapsed : 1);
        float mbPerSec = (avgFps * DOOM_PANEL_W * DOOM_PANEL_H * 2.039f) / (1024.0f * 1024.0f);
        if (minFps == 9999) minFps = (int)avgFps;

        uint32_t mvLoadSum = 0;
        for (int i = 0; i < 8; i++) mvLoadSum += analogReadMilliVolts(DOOM_PIN_BAT_ADC);
        float vLoad = (mvLoadSum / 8.0f) * 2.039f / 1000.0f;
        int vDropMv = (int)((vIdle - vLoad) * 1000.0f);
        if (vDropMv < 0) vDropMv = 0;

        float tempC = temperatureRead();
        uint32_t cpuMhz = getCpuFrequencyMhz();
        uint32_t freeSramKb = ESP.getFreeHeap() / 1024;
        uint32_t freePsramKb = ESP.getFreePsram() / 1024;
        uint32_t upSec = millis() / 1000;

        LittleFS.begin(true);
        float usedMb = LittleFS.usedBytes() / (1024.0f * 1024.0f);
        float totalMb = LittleFS.totalBytes() / (1024.0f * 1024.0f);

        _gfx->fillScreen(0x0000);
        _gfx->setTextColor(0x07E0);
        _gfx->setTextSize(1);
        _gfx->setCursor(6, 4);
        _gfx->printf("ESP32-S3 @ %luMHz", cpuMhz);

        _gfx->setTextColor(0xFFFF);
        _gfx->setCursor(6, 17);
        _gfx->printf("SPI : %.1fFPS (min %d)", avgFps, minFps);
        _gfx->setCursor(6, 29);
        _gfx->printf("BUS : %.2f MB/s", mbPerSec);
        _gfx->setCursor(6, 41);
        _gfx->printf("PSRM: %.1fMB/s (%luK)", psramMbSec, freePsramKb);
        _gfx->setCursor(6, 53);
        _gfx->printf("SRAM: %luKB free", freeSramKb);
        _gfx->setCursor(6, 65);
        _gfx->printf("TEMP: %.1f C", tempC);
        _gfx->setCursor(6, 77);
        if (vLoad > 1.5f)
            _gfx->printf("BAT : %.2fV (-%dmV)", vLoad, vDropMv);
        else
            _gfx->print("BAT : USB POWER");
        _gfx->setCursor(6, 89);
        _gfx->printf("FS  : %.1f/%.1f MB", usedMb, totalMb);
        _gfx->setCursor(6, 101);
        _gfx->printf("UP  : %lum %lus", upSec / 60, upSec % 60);

        _gfx->setTextColor(0xFFE0);
        _gfx->setCursor(6, 116);
        _gfx->println("Press B to exit...");
        delay(300);
        while (digitalRead(DOOM_PIN_BTN_B) == HIGH && digitalRead(DOOM_PIN_BTN_A) == HIGH) {
            delay(20);
        }
        while (digitalRead(DOOM_PIN_BTN_B) == LOW || digitalRead(DOOM_PIN_BTN_A) == LOW) delay(15);
        delay(120);
        _gfx->fillScreen(0x0000);
    }

    void runHardwareTest()
    {
        if (!_gfx) return;

        struct BtnBox { const char* name; int pin; int x; int y; int w; int h; uint32_t freq; bool prev; };
        BtnBox btns[8] = {
            {"UP",  DOOM_PIN_BTN_UP,     26, 26, 22, 18, 523, false},
            {"DN",  DOOM_PIN_BTN_DOWN,   26, 66, 22, 18, 392, false},
            {"LT",  DOOM_PIN_BTN_LEFT,    4, 46, 22, 18, 440, false},
            {"RT",  DOOM_PIN_BTN_RIGHT,  48, 46, 22, 18, 494, false},
            {"SEL", DOOM_PIN_BTN_SELECT, 76, 68, 24, 16, 330, false},
            {"STA", DOOM_PIN_BTN_START, 104, 68, 24, 16, 349, false},
            {"B",   DOOM_PIN_BTN_B,     112, 42, 20, 18, 587, false},
            {"A",   DOOM_PIN_BTN_A,     134, 34, 20, 18, 659, false}
        };

        if (DOOM_PIN_AUDIO >= 0) {
            ledcAttach(DOOM_PIN_AUDIO, 1000, 8);
            ledcWrite(DOOM_PIN_AUDIO, 0);
        }

        _gfx->fillScreen(0x0000);
        _gfx->setTextColor(0x07E0);
        _gfx->setTextSize(1);
        _gfx->setCursor(6, 6);
        _gfx->print("PAD & AUDIO TEST");

        while (digitalRead(DOOM_PIN_BTN_A) == LOW) delay(10);

        uint32_t lastVoltMs = 0;
        while (true)
        {
            if (digitalRead(DOOM_PIN_BTN_START) == LOW && digitalRead(DOOM_PIN_BTN_SELECT) == LOW) {
                while (digitalRead(DOOM_PIN_BTN_START) == LOW || digitalRead(DOOM_PIN_BTN_SELECT) == LOW) delay(15);
                delay(150);
                break;
            }

            bool anyPressed = false;
            for (int i = 0; i < 8; i++)
            {
                bool isDown = (digitalRead(btns[i].pin) == LOW);
                if (isDown)
                {
                    anyPressed = true;
                    if (DOOM_PIN_AUDIO >= 0 && !btns[i].prev) {
                        ledcWriteTone(DOOM_PIN_AUDIO, btns[i].freq);
                    }
                }
                if (isDown != btns[i].prev || lastVoltMs == 0)
                {
                    uint16_t fill = isDown ? 0x07E0 : 0x2104;
                    uint16_t txt  = isDown ? 0x0000 : 0xFFFF;
                    _gfx->fillRect(btns[i].x, btns[i].y, btns[i].w, btns[i].h, fill);
                    _gfx->drawRect(btns[i].x, btns[i].y, btns[i].w, btns[i].h, 0xFFFF);
                    _gfx->setTextColor(txt);
                    _gfx->setCursor(btns[i].x + 3, btns[i].y + 5);
                    _gfx->print(btns[i].name);
                    btns[i].prev = isDown;
                }
            }

            if (!anyPressed && DOOM_PIN_AUDIO >= 0) {
                ledcWrite(DOOM_PIN_AUDIO, 0);
            }

            uint32_t now = millis();
            if (now - lastVoltMs >= 1000)
            {
                lastVoltMs = now;
                uint32_t mvSum = 0;
                for (int k = 0; k < 8; k++) mvSum += analogReadMilliVolts(DOOM_PIN_BAT_ADC);
                float vBat = (mvSum / 8.0f) * 2.039f / 1000.0f;
                int pct = (int)((vBat - 3.40f) * 100.0f / (4.18f - 3.40f));
                if (pct < 0) pct = 0;
                if (pct > 100) pct = 100;

                _gfx->fillRect(6, 94, 148, 30, 0x0000);
                _gfx->setTextColor(0xFFE0);
                _gfx->setCursor(6, 96);
                _gfx->printf("BAT: %.2fV (%d%%)", vBat, pct);
                _gfx->setTextColor(0xBDF7);
                _gfx->setCursor(6, 112);
                _gfx->print("SEL+START -> DOOM");
            }
            delay(15);
        }

        if (DOOM_PIN_AUDIO >= 0) {
            ledcWrite(DOOM_PIN_AUDIO, 0);
            ledcDetach(DOOM_PIN_AUDIO);
        }
        _gfx->fillScreen(0x0000);
    }

    String selectWadMenu(fs::FS &intFs, fs::FS* sdFs, bool &useSd, String &pwadOut)
    {
        struct WadItem { String path; String name; String sizeStr; bool onSd; bool isPwad; };
        std::vector<WadItem> wads;

        auto scanDir = [&](fs::FS &fs, bool isSd) {
            File root = fs.open("/");
            if (!root || !root.isDirectory()) return;
            File f = root.openNextFile();
            while (f) {
                if (!f.isDirectory()) {
                    String raw = String(f.name());
                    int sl = raw.lastIndexOf('/');
                    String base = (sl >= 0) ? raw.substring(sl + 1) : raw;
                    String low = base;
                    low.toLowerCase();
                    if (!base.startsWith(".") && low.endsWith(".wad")) {
                        char magic[5] = {0};
                        f.read((uint8_t*)magic, 4);
                        bool isPwad = (strncmp(magic, "PWAD", 4) == 0);
                        float mb = f.size() / (1024.0f * 1024.0f);
                        char sz[10];
                        snprintf(sz, sizeof(sz), "%.1fM", mb);
                        String dispName = base;
                        if (dispName.length() > 12) dispName = dispName.substring(0, 11) + "~";
                        wads.push_back({"/" + base, dispName, String(sz), isSd, isPwad});
                    }
                }
                f = root.openNextFile();
            }
        };

        if (sdFs) scanDir(*sdFs, true);
        scanDir(intFs, false);

        useSd = false;
        pwadOut = "";
        if (wads.empty()) return String(DOOM_WAD_PATH);

        Preferences tp;
        tp.begin("sys_cfg", true);
        uint8_t thm = tp.getUChar("thm", 0) % 5;
        tp.end();
        static const uint16_t accCols[5] = {0x07FF, 0x07E0, 0xFD20, 0xF800, 0xF81F};
        static const uint16_t hdrCols[5] = {0x0861, 0x0200, 0x4100, 0x4000, 0x4008};
        uint16_t acc = accCols[thm];
        uint16_t hdrBg = hdrCols[thm];

        auto runList = [&](const std::vector<WadItem> &list, const char* title) -> int {
            int sel = 0, topIdx = 0;
            const int VISIBLE = 5;
            int total = (int)list.size();
            bool redraw = true;
            while (true) {
                if (redraw) {
                    _gfx->fillScreen(0x0000);
                    _gfx->fillRect(0, 0, DOOM_PANEL_W, 16, hdrBg);
                    _gfx->drawFastHLine(0, 16, DOOM_PANEL_W, acc);
                    _gfx->setTextColor(acc);
                    _gfx->setTextSize(1);
                    _gfx->setCursor(6, 4);
                    _gfx->printf("%s (%d/%d)", title, sel + 1, total);
                    drawMiniBatteryOnGfx(true);

                    if (sel < topIdx) topIdx = sel;
                    if (sel >= topIdx + VISIBLE) topIdx = sel - VISIBLE + 1;

                    for (int i = 0; i < VISIBLE && (topIdx + i) < total; i++) {
                        int idx = topIdx + i;
                        int y = 21 + i * 18;
                        if (idx == sel) {
                            _gfx->fillRoundRect(5, y - 2, DOOM_PANEL_W - 16, 15, 4, acc);
                            _gfx->setTextColor(0x0000);
                        } else {
                            _gfx->drawRoundRect(5, y - 2, DOOM_PANEL_W - 16, 15, 4, 0x2104);
                            _gfx->setTextColor(0xFFFF);
                        }
                        _gfx->setCursor(8, y + 2);
                        _gfx->print(list[idx].isPwad ? "PW:" : (list[idx].onSd ? "SD:" : "IN:"));
                        _gfx->print(list[idx].name);

                        int szW = list[idx].sizeStr.length() * 6;
                        _gfx->setCursor(DOOM_PANEL_W - 14 - szW, y + 2);
                        _gfx->print(list[idx].sizeStr);
                    }

                    if (total > VISIBLE) {
                        _gfx->drawRect(DOOM_PANEL_W - 8, 20, 4, 90, 0x4208);
                        int barH = (90 * VISIBLE) / total;
                        if (barH < 8) barH = 8;
                        int barY = 20 + (sel * (90 - barH)) / (total - 1);
                        _gfx->fillRect(DOOM_PANEL_W - 8, barY, 4, barH, acc);
                    }

                    _gfx->setTextColor(0x9CD3);
                    _gfx->setCursor(6, 116);
                    _gfx->print("A:PLAY        B:BACK");
                    redraw = false;
                }

                if (digitalRead(DOOM_PIN_BTN_UP) == LOW) {
                    sel = (sel - 1 + total) % total; redraw = true; delay(150);
                } else if (digitalRead(DOOM_PIN_BTN_DOWN) == LOW) {
                    sel = (sel + 1) % total; redraw = true; delay(150);
                } else if (digitalRead(DOOM_PIN_BTN_B) == LOW) {
                    while (digitalRead(DOOM_PIN_BTN_B) == LOW) delay(10);
                    _gfx->fillScreen(0x0000);
                    return -1;
                } else if (digitalRead(DOOM_PIN_BTN_A) == LOW || digitalRead(DOOM_PIN_BTN_START) == LOW) {
                    while (digitalRead(DOOM_PIN_BTN_A) == LOW || digitalRead(DOOM_PIN_BTN_START) == LOW) delay(10);
                    _gfx->fillScreen(0x0000);
                    return sel;
                }
                delay(15);
            }
        };

        while (true) {
            int idx = runList(wads, "SELECT WAD");
            if (idx < 0) return "";

            if (!wads[idx].isPwad) {
                useSd = wads[idx].onSd;
                pwadOut = "";
                return wads[idx].path;
            }

            // Выбран PWAD (мод) -> собираем список IWAD-ов с той же ФС (или всех доступных)
            std::vector<WadItem> iwads;
            for (auto &w : wads) {
                if (!w.isPwad && w.onSd == wads[idx].onSd) iwads.push_back(w);
            }
            if (iwads.empty()) {
                for (auto &w : wads) if (!w.isPwad) iwads.push_back(w);
            }
            if (iwads.empty()) return "";

            int baseIdx = runList(iwads, "BASE IWAD");
            if (baseIdx >= 0) {
                useSd = iwads[baseIdx].onSd;
                pwadOut = wads[idx].path;
                return iwads[baseIdx].path;
            }
        }
    }

    void checkBatteryGuard()
    {
        static uint32_t lastEcoChk = 0;
        if (millis() - lastEcoChk > 4000) {
            lastEcoChk = millis();
            float v = (analogReadMilliVolts(DOOM_PIN_BAT_ADC) * 2.039f) / 1000.0f;
            if (v > 2.5f && v < 3.45f && _curPwm > 88) {
                writeBacklightPwm(88);
            }
        }

        static uint32_t lastCheck = 0;
        static int strikes = 0;
        uint32_t now = millis();
        if (now - lastCheck < 2000) return;
        lastCheck = now;

        uint32_t mvSum = 0;
        for (int i = 0; i < 8; i++) mvSum += analogReadMilliVolts(DOOM_PIN_BAT_ADC);
        float vBat = (mvSum / 8.0f) * 2.039f / 1000.0f;

        if (vBat > 1.50f && vBat < 3.30f)
        {
            strikes++;
            if (strikes >= 2)
            {
                _gfx->fillScreen(0x0000);
                _gfx->setTextColor(0xF800);
                _gfx->setTextSize(1);
                _gfx->setCursor(18, 52);
                _gfx->printf("LOW BATTERY: %.2fV", vBat);
                _gfx->setTextColor(0xFFFF);
                _gfx->setCursor(22, 68);
                _gfx->print("POWER OFF (SLEEP)");
                delay(2500);
                if (DOOM_PIN_LCD_BLK >= 0) digitalWrite(DOOM_PIN_LCD_BLK, LOW);
                esp_deep_sleep_start();
            }
        }
        else strikes = 0;
    }

    void drawMiniBatteryOnGfx(bool force = true)
    {
        if (!_gfx) return;
        static uint32_t lastDraw = 0;
        uint32_t now = millis();
        if (!force && (now - lastDraw < 2000) && lastDraw != 0) return;
        lastDraw = now;

        int pct = _cachedBatPct;

        int x0 = DOOM_PANEL_W - 11;
        int y0 = 2;
        _gfx->fillRect(x0, y0, 8, 5, 0x0000);
        _gfx->drawRect(x0, y0, 8, 5, 0xFFFF);
        _gfx->drawFastVLine(x0 + 8, y0 + 1, 3, 0xFFFF);

        uint16_t col = 0x07E0;
        if (pct <= 20) col = 0xF800;
        else if (pct <= 50) col = 0xFFE0;

        int fillW = (pct * 6 + 50) / 100;
        if (fillW > 6) fillW = 6;
        if (fillW < 1 && pct > 0) fillW = 1;
        if (fillW > 0) _gfx->fillRect(x0 + 1, y0 + 1, fillW, 3, col);
    }

    void drawGlyph5x7(int x, int y, char ch, uint16_t col, int scale)
    {
        static const struct { char c; uint8_t col[5]; } glyphs[] = {
            {'E', {0x7F,0x49,0x49,0x49,0x41}}, {'S', {0x46,0x49,0x49,0x49,0x31}},
            {'P', {0x7F,0x09,0x09,0x09,0x06}}, {'-', {0x08,0x08,0x08,0x08,0x08}},
            {'D', {0x7F,0x41,0x41,0x22,0x1C}}, {'O', {0x3E,0x41,0x41,0x41,0x3E}},
            {'M', {0x7F,0x02,0x0C,0x02,0x7F}}, {'C', {0x3E,0x41,0x41,0x41,0x22}},
            {'K', {0x7F,0x08,0x14,0x22,0x41}}, {'T', {0x01,0x01,0x7F,0x01,0x01}},
            {'I', {0x00,0x41,0x7F,0x41,0x00}}, {'N', {0x7F,0x04,0x08,0x10,0x7F}},
            {'b', {0x7F,0x48,0x44,0x44,0x38}}, {'y', {0x0C,0x50,0x50,0x50,0x3C}},
            {'X', {0x63,0x14,0x08,0x14,0x63}}, {'9', {0x06,0x49,0x49,0x29,0x1E}},
            {' ', {0x00,0x00,0x00,0x00,0x00}}
        };
        const uint8_t* bitmap = nullptr;
        for (const auto& g : glyphs) if (g.c == ch) { bitmap = g.col; break; }
        if (!bitmap) return;

        for (int cx = 0; cx < 5; cx++) {
            uint8_t bits = bitmap[cx];
            for (int cy = 0; cy < 7; cy++) {
                if (bits & (1 << cy)) {
                    for (int sy = 0; sy < scale; sy++) {
                        int py = y + cy * scale + sy;
                        if (py < 0 || py >= DOOM_PANEL_H) continue;
                        for (int sx = 0; sx < scale; sx++) {
                            int px = x + cx * scale + sx;
                            if (px >= 0 && px < DOOM_PANEL_W)
                                _fb[py * DOOM_PANEL_W + px] = col;
                        }
                    }
                }
            }
        }
    }

    void drawTextToFb(int x, int y, const char* str, uint16_t col, int scale)
    {
        for (int i = 0; str[i]; i++)
            drawGlyph5x7(x + i * 6 * scale, y, str[i], col, scale);
    }

    void showBootSplash(int audioPin)
    {
        if (!_gfx || !_fb) return;

        static const uint16_t firePal[36] = {
            0x0000, 0x1000, 0x2000, 0x3000, 0x4000, 0x5000, 0x6000, 0x7800,
            0x8800, 0x9800, 0xA800, 0xB800, 0xC800, 0xD800, 0xE800, 0xF800,
            0xF8A0, 0xF940, 0xF9E0, 0xFA80, 0xFB20, 0xFBC0, 0xFC60, 0xFD00,
            0xFDA0, 0xFE40, 0xFEE0, 0xFF80, 0xFFE0, 0xFFE4, 0xFFE8, 0xFFEC,
            0xFFF0, 0xFFF4, 0xFFFA, 0xFFFF
        };

        const int FW = 80, FH = 64;
        uint8_t heat[FH * FW];
        memset(heat, 0, sizeof(heat));
        for (int x = 0; x < FW; x++) heat[(FH - 1) * FW + x] = 35;

        for (int frame = 0; frame < 48; frame++)
        {
            for (int x = 0; x < FW; x++) {
                for (int y = 1; y < FH; y++) {
                    uint8_t p = heat[y * FW + x];
                    if (p == 0) {
                        heat[(y - 1) * FW + x] = 0;
                    } else {
                        uint8_t randIdx = random(0, 4);
                        int dstX = x - (randIdx & 1) + 1;
                        if (dstX < 0) dstX = 0;
                        if (dstX >= FW) dstX = FW - 1;
                        int nextP = (int)p - (randIdx & 1);
                        heat[(y - 1) * FW + dstX] = (nextP > 0) ? (uint8_t)nextP : 0;
                    }
                }
            }

            for (int y = 0; y < FH; y++) {
                for (int x = 0; x < FW; x++) {
                    uint16_t c = firePal[heat[y * FW + x]];
                    int dy = y * 2, dx = x * 2;
                    _fb[dy * DOOM_PANEL_W + dx] = c;
                    _fb[dy * DOOM_PANEL_W + dx + 1] = c;
                    _fb[(dy + 1) * DOOM_PANEL_W + dx] = c;
                    _fb[(dy + 1) * DOOM_PANEL_W + dx + 1] = c;
                }
            }

            drawTextToFb(34, 24, "ESP-DOOM", 0x0000, 2);
            drawTextToFb(32, 22, "ESP-DOOM", 0xFFFF, 2);
            drawTextToFb(39, 47, "POCKET EDITION", 0x0000, 1);
            drawTextToFb(38, 46, "POCKET EDITION", 0xFFE0, 1);
            drawTextToFb(63, 62, "by X99", 0x0000, 1);
            drawTextToFb(62, 61, "by X99", 0x07E0, 1);

            _gfx->draw16bitRGBBitmap(0, 0, _fb, DOOM_PANEL_W, DOOM_PANEL_H);
            delay(25);
        }

        delay(350);
        _gfx->fillScreen(0x0000);
    }

    void drawStrToFb(int x, int y, const char* str, uint16_t col)
    {
        static const struct { char c; uint8_t b[5]; } f[] = {
            {'0',{7,5,5,5,7}},{'1',{2,6,2,2,7}},{'2',{7,1,7,4,7}},{'3',{7,1,7,1,7}},{'4',{5,5,7,1,1}},
            {'5',{7,4,7,1,7}},{'6',{7,4,7,5,7}},{'7',{7,1,2,2,2}},{'8',{7,5,7,5,7}},{'9',{7,5,7,1,7}},
            {'F',{7,4,6,4,4}},{'U',{5,5,5,5,7}},{'R',{6,5,6,5,5}},{'M',{5,7,5,5,5}},{'A',{2,5,7,5,5}},
            {'K',{5,5,6,5,5}},{'3',{7,1,7,1,7}},{'D',{6,5,5,5,6}},{'P',{6,5,6,4,4}},{'S',{7,4,7,1,7}},
            {'T',{7,2,2,2,2}},{'C',{7,4,4,4,7}},{'B',{6,5,6,5,6}},{'V',{5,5,5,5,2}},{'E',{7,4,6,4,7}},
            {'X',{5,5,2,5,5}},{'L',{4,4,4,4,7}},{'O',{7,5,5,5,7}},{'N',{5,7,7,5,5}},{'G',{7,4,5,5,7}},
            {'.',{0,0,0,0,2}},{':',{0,2,0,2,0}},{'%',{5,1,2,4,5}},{' ',{0,0,0,0,0}}
        };
        for (int i = 0; str[i]; i++) {
            char ch = str[i];
            if (ch >= 'a' && ch <= 'z') ch -= 32;
            const uint8_t* bm = nullptr;
            for (const auto& g : f) if (g.c == ch) { bm = g.b; break; }
            if (!bm) continue;
            for (int r = 0; r < 5; r++) {
                uint8_t row = bm[r];
                for (int c = 0; c < 3; c++) {
                    if (row & (4 >> c)) {
                        int px = x + i * 4 + c, py = y + r;
                        if (px >= 0 && px < DOOM_PANEL_W && py >= 0 && py < DOOM_PANEL_H)
                            _fb[py * DOOM_PANEL_W + px] = col;
                    }
                }
            }
        }
    }

    struct FurmarkJob {
        uint16_t* fb;
        float* zbuf;
        float A, B, phase;
        volatile bool done;
        volatile bool exitFlag;
        TaskHandle_t worker;
    };

    static void renderTorusHalf(uint16_t* fb, float* zbuf, float A, float B, float phase, float tStart, float tEnd)
    {
        static const uint16_t furPal[16] = {
            0x1800, 0x3000, 0x4800, 0x6000, 0x8000, 0xA000, 0xC000, 0xE800,
            0xF8E0, 0xFA20, 0xFB80, 0xFCE0, 0xFE40, 0xFF60, 0xFFE8, 0xFFFF
        };
        float cosA = cosf(A), sinA = sinf(A);
        float cosB = cosf(B), sinB = sinf(B);

        for (float theta = tStart; theta < tEnd; theta += 0.068f)
        {
            float costheta = cosf(theta), sintheta = sinf(theta);
            float furWave1 = sinf(theta * 14.0f + phase);
            for (float phi = 0.0f; phi < 6.28318f; phi += 0.030f)
            {
                float cosphi = cosf(phi), sinphi = sinf(phi);
                // Процедурный рельеф "меха" + FPU нагрузка
                float fur = 0.08f * furWave1 * cosf(phi * 18.0f - phase * 1.3f);
                float rTube = 1.0f + fur;
                float circlex = 2.05f + rTube * costheta;
                float circley = rTube * sintheta;

                float x = circlex * (cosB * cosphi + sinA * sinB * sinphi) - circley * cosA * sinB;
                float y = circlex * (sinB * cosphi - sinA * cosB * sinphi) + circley * cosA * cosB;
                float z = 5.1f + cosA * circlex * sinphi + circley * sinA;
                float ooz = 1.0f / z;

                int xp = (int)(80.0f + 132.0f * ooz * x);
                int yp = (int)(65.0f - 132.0f * ooz * y);

                float L = cosphi * costheta * sinB - cosA * costheta * sinphi - sinA * sintheta +
                          cosB * (cosA * sintheta - costheta * sinA * sinphi);

                if (L > -0.15f && xp >= 0 && xp < 160 && yp >= 10 && yp < 118)
                {
                    int idx = yp * 160 + xp;
                    if (ooz > zbuf[idx])
                    {
                        zbuf[idx] = ooz;
                        float diff = (L > 0.0f) ? L : 0.0f;
                        float spec = diff * diff * diff * diff; // Блик по Фонгу (L^4)
                        float shade = diff * 0.78f + spec * 0.65f + (fur * 2.2f);
                        int lum = (int)(shade * 12.0f);
                        if (lum < 0) lum = 0;
                        if (lum > 15) lum = 15;
                        fb[idx] = furPal[lum];
                    }
                }
            }
        }
    }

    static void core0FurmarkWorker(void* param)
    {
        FurmarkJob* job = (FurmarkJob*)param;
        while (true)
        {
            ulTaskNotifyTake(pdTRUE, portMAX_DELAY);
            if (job->exitFlag) break;
            renderTorusHalf(job->fb, job->zbuf, job->A, job->B, job->phase, 0.0f, 3.14159f);
            job->done = true;
        }
        vTaskDelete(NULL);
    }

    void runFurmarkTest()
    {
        if (!_gfx || !_fb) return;

        float* zbuf = (float*)malloc(160 * 128 * sizeof(float));
        if (!zbuf) return;

        FurmarkJob job;
        job.fb = _fb;
        job.zbuf = zbuf;
        job.A = 0.0f;
        job.B = 0.0f;
        job.phase = 0.0f;
        job.done = true;
        job.exitFlag = false;
        job.worker = nullptr;

        xTaskCreatePinnedToCore(core0FurmarkWorker, "fur_c0", 3072, &job, 1, &job.worker, 0);

        const uint16_t ringPal[8] = {0x0015, 0x019F, 0x033F, 0x04DF, 0x067F, 0x07FF, 0x87FF, 0xFFFF};
        uint32_t frames = 0, totalFrames = 0, startMs = millis(), lastStatMs = startMs;
        int curFps = 0, avgFps = 0;
        float smoothTemp = temperatureRead();
        float maxTemp = smoothTemp;
        float curBat = 0.0f;
        {
            uint32_t s = 0;
            for (int k = 0; k < 8; k++) s += analogReadMilliVolts(DOOM_PIN_BAT_ADC);
            curBat = (s / 8.0f) * 2.039f / 1000.0f;
        }

        char topStr[36];
        char botStr[40];
        snprintf(topStr, sizeof(topStr), "FURMARK EX  --FPS AVG:--");
        if (curBat > 1.5f) snprintf(botStr, sizeof(botStr), "T:%.1fC MX:%.1fC %.2fV", smoothTemp, maxTemp, curBat);
        else snprintf(botStr, sizeof(botStr), "T:%.1fC MX:%.1fC USB B:EX", smoothTemp, maxTemp);

        while (true)
        {
            if (digitalRead(DOOM_PIN_BTN_B) == LOW) {
                job.exitFlag = true;
                if (job.worker) xTaskNotifyGive(job.worker);
                while (digitalRead(DOOM_PIN_BTN_B) == LOW) delay(15);
                delay(150);
                free(zbuf);
                _gfx->fillScreen(0x0000);
                return;
            }

            memset(_fb, 0, DOOM_PANEL_W * DOOM_PANEL_H * sizeof(uint16_t));
            for (int i = 0; i < 160 * 128; i++) zbuf[i] = 0.0f;

            // Запускаем Core 0 на первую половину бублика, Core 1 считает вторую половину параллельно!
            job.done = false;
            if (job.worker) xTaskNotifyGive(job.worker);
            renderTorusHalf(_fb, zbuf, job.A, job.B, job.phase, 3.14159f, 6.28318f);
            while (!job.done) { taskYIELD(); }

            // Вращающееся плазменное кольцо-сателлит вокруг бублика (с Z-буфером)
            float rA = -job.B * 1.4f, rB = job.A * 1.2f;
            float crA = cosf(rA), srA = sinf(rA), crB = cosf(rB), srB = sinf(rB);
            for (float a = 0.0f; a < 6.28318f; a += 0.018f)
            {
                float pulse = 3.35f + 0.14f * sinf(a * 12.0f + job.phase * 2.0f);
                float rx0 = pulse * cosf(a);
                float ry0 = pulse * sinf(a);
                float rz0 = 0.12f * cosf(a * 6.0f - job.phase);

                float x = rx0 * crB - rz0 * srB;
                float y1 = ry0 * crA - (rx0 * srB + rz0 * crB) * srA;
                float z = 5.1f + ry0 * srA + (rx0 * srB + rz0 * crB) * crA;
                float ooz = 1.0f / z;

                int xp = (int)(80.0f + 132.0f * ooz * x);
                int yp = (int)(65.0f - 132.0f * ooz * y1);
                if (xp >= 0 && xp < 160 && yp >= 10 && yp < 118)
                {
                    int idx = yp * 160 + xp;
                    if (ooz > zbuf[idx])
                    {
                        zbuf[idx] = ooz;
                        int ci = (int)((sinf(a * 4.0f + job.phase * 3.0f) + 1.0f) * 3.9f);
                        if (ci < 0) ci = 0;
                        if (ci > 7) ci = 7;
                        _fb[idx] = ringPal[ci];
                    }
                }
            }

            job.A += 0.08f; if (job.A >= 6.28318f) job.A -= 6.28318f;
            job.B += 0.05f; if (job.B >= 6.28318f) job.B -= 6.28318f;
            job.phase += 0.22f; if (job.phase >= 6.28318f) job.phase -= 6.28318f;

            frames++;
            totalFrames++;
            uint32_t now = millis();
            if (now - lastStatMs >= 1000)
            {
                curFps = frames;
                frames = 0;
                lastStatMs = now;
                uint32_t el = (now - startMs) / 1000;
                avgFps = (el > 0) ? (int)(totalFrames / el) : curFps;

                float tSum = 0.0f;
                for (int k = 0; k < 8; k++) tSum += temperatureRead();
                smoothTemp = smoothTemp * 0.6f + (tSum / 8.0f) * 0.4f;
                if (smoothTemp > maxTemp) maxTemp = smoothTemp;

                uint32_t s = 0;
                for (int k = 0; k < 8; k++) s += analogReadMilliVolts(DOOM_PIN_BAT_ADC);
                curBat = (s / 8.0f) * 2.039f / 1000.0f;
                checkBatteryGuard();

                snprintf(topStr, sizeof(topStr), "FURMARK EX %2dFPS AVG:%2d", curFps, avgFps);
                if (curBat > 1.5f) snprintf(botStr, sizeof(botStr), "T:%.1fC MX:%.1fC %.2fV", smoothTemp, maxTemp, curBat);
                else snprintf(botStr, sizeof(botStr), "T:%.1fC MX:%.1fC USB B:EX", smoothTemp, maxTemp);
            }

            drawStrToFb(3, 2, topStr, 0x07E0);
            drawStrToFb(3, 121, botStr, 0xFFE0);

            _gfx->draw16bitRGBBitmap(0, 0, _fb, DOOM_PANEL_W, DOOM_PANEL_H);
        }
    }

    void runSoundDemo(int audioPin)
    {
        if (!_gfx || !_fb) return;

        struct Note { uint16_t freq; uint16_t dur; };

        // Трек 0: DOOM E1M1 (At Doom's Gate)
        static const Note trackDoom[] = {
            {165,110},{165,110},{330,110},{165,110},{165,110},{294,110},{165,110},{165,110},
            {262,110},{165,110},{165,110},{247,110},{165,110},{165,110},{262,110},{294,110},
            {165,110},{165,110},{330,110},{165,110},{165,110},{294,110},{165,110},{165,110},
            {262,110},{165,110},{165,110},{247,360},{0,90}
        };
        const int lenDoom = sizeof(trackDoom) / sizeof(trackDoom[0]);

        // Трек 1: TETRIS (Коробейники)
        static const Note trackTetris[] = {
            {659,320},{494,160},{523,160},{587,320},{523,160},{494,160},
            {440,320},{440,160},{523,160},{659,320},{587,160},{523,160},
            {494,480},{523,160},{587,320},{659,320},
            {523,320},{440,320},{440,360},{0,120},
            {587,480},{698,160},{880,320},{784,160},{698,160},
            {659,480},{523,160},{659,320},{587,160},{523,160},
            {494,320},{494,160},{523,160},{587,320},{659,320},
            {523,320},{440,320},{440,360},{0,160}
        };
        const int lenTetris = sizeof(trackTetris) / sizeof(trackTetris[0]);

        if (audioPin >= 0) {
            ledcAttach(audioPin, 1000, 8);
            ledcWrite(audioPin, 0);
        }

        int trackIdx = 0;
        int noteIdx = 0;
        uint32_t noteStart = millis();
        float bars[12] = {0};
        bool prevSwitch = false;

        while (true)
        {
            if (digitalRead(DOOM_PIN_BTN_B) == LOW) {
                if (audioPin >= 0) { ledcWrite(audioPin, 0); ledcDetach(audioPin); }
                while (digitalRead(DOOM_PIN_BTN_B) == LOW) delay(15);
                delay(150);
                _gfx->fillScreen(0x0000);
                return;
            }

            bool swDown = (digitalRead(DOOM_PIN_BTN_LEFT) == LOW || digitalRead(DOOM_PIN_BTN_RIGHT) == LOW || digitalRead(DOOM_PIN_BTN_A) == LOW);
            if (swDown && !prevSwitch) {
                trackIdx = 1 - trackIdx;
                noteIdx = 0;
                noteStart = millis();
            }
            prevSwitch = swDown;

            const Note* curTrack = (trackIdx == 0) ? trackDoom : trackTetris;
            int curLen = (trackIdx == 0) ? lenDoom : lenTetris;
            Note n = curTrack[noteIdx];

            uint32_t now = millis();
            if (now - noteStart >= n.dur) {
                noteIdx = (noteIdx + 1) % curLen;
                noteStart = now;
                n = curTrack[noteIdx];
                if (audioPin >= 0) {
                    if (n.freq > 0) ledcWriteTone(audioPin, n.freq);
                    else ledcWrite(audioPin, 0);
                }
                if (n.freq > 0) {
                    int center = (n.freq - 140) / 65;
                    if (center < 0) center = 0;
                    if (center > 11) center = 11;
                    for (int b = 0; b < 12; b++) {
                        int dist = abs(b - center);
                        float targetH = 68.0f - dist * 13.0f + random(-6, 8);
                        if (targetH > bars[b]) bars[b] = targetH;
                    }
                }
            } else if (now - noteStart >= (uint32_t)(n.dur * 0.85f)) {
                // Короткая пауза между нотами для чёткой артикуляции риффа
                if (audioPin >= 0) ledcWrite(audioPin, 0);
            }

            // Плавное затухание столбиков эквалайзера
            for (int b = 0; b < 12; b++) {
                bars[b] *= 0.88f;
                if (bars[b] < 2.0f) bars[b] = 2.0f;
                if (bars[b] > 76.0f) bars[b] = 76.0f;
            }

            memset(_fb, 0, DOOM_PANEL_W * DOOM_PANEL_H * sizeof(uint16_t));

            // Рисуем 12 столбиков спектрального эквалайзера
            for (int b = 0; b < 12; b++) {
                int bx = 10 + b * 12;
                int bh = (int)bars[b];
                for (int y = 0; y < bh; y += 3) {
                    int py = 104 - y;
                    if (py < 24) break;
                    uint16_t col = 0x07E0; // зелёный низ
                    if (y > 48) col = 0xF800; // красный пик
                    else if (y > 28) col = 0xFFE0; // жёлтая середина
                    for (int dy = 0; dy < 2; dy++)
                        for (int dx = 0; dx < 9; dx++)
                            _fb[(py - dy) * DOOM_PANEL_W + (bx + dx)] = col;
                }
            }

            drawStrToFb(6, 5, (trackIdx == 0) ? "1/2: DOOM E1M1" : "2/2: TETRIS THEME", 0x07E0);
            drawStrToFb(6, 118, "L/R:TRACK        B:EXIT", 0xFFE0);

            _gfx->draw16bitRGBBitmap(0, 0, _fb, DOOM_PANEL_W, DOOM_PANEL_H);
            checkBatteryGuard();
            delay(18);
        }
    }

    void applyDisplaySettings()
    {
        if (!_gfx) return;
        Preferences p;
        p.begin("sys_cfg", true);
        uint8_t rot = p.getUChar("rot", 1);      // 1 = стандартный альбомный (90°), 3 = перевёрнутый (270°)
        bool inv = p.getBool("inv", false);
        p.end();
        _gfx->setRotation(rot);
        _gfx->invertDisplay(inv);
    }

    void setSpiClockMode(uint8_t spiId)
    {
        spiId %= 3;
        Preferences p;
        p.begin("sys_cfg", false);
        p.putUChar("spi_id", spiId);
        p.end();
        uint32_t spiFreq = (spiId == 0) ? 80000000 : ((spiId == 1) ? 40000000 : 26666667);
        if (_gfx) {
            _gfx->begin(spiFreq);
            applyDisplaySettings();
        }
    }

    uint8_t _blId = 4;
    uint8_t _curPwm = 255;

    static uint8_t blLevelToPwm(uint8_t id) {
        static const uint8_t tbl[5] = {42, 88, 140, 196, 255};
        return tbl[id % 5];
    }

    void writeBacklightPwm(uint8_t pwm) {
        _curPwm = pwm;
        if (DOOM_PIN_LCD_BLK >= 0) ledcWrite(DOOM_PIN_LCD_BLK, pwm);
    }

    void fadeBacklightTo(uint8_t targetPwm, int stepDelayMs = 6) {
        if (DOOM_PIN_LCD_BLK < 0) return;
        int cur = _curPwm;
        int step = (targetPwm > cur) ? 8 : -8;
        while (cur != targetPwm) {
            cur += step;
            if ((step > 0 && cur > targetPwm) || (step < 0 && cur < targetPwm)) cur = targetPwm;
            writeBacklightPwm((uint8_t)cur);
            delay(stepDelayMs);
        }
    }

    void applyBacklightImmediate() {
        writeBacklightPwm(blLevelToPwm(_blId));
    }

    uint8_t getBacklightId() const { return _blId; }

    void setBacklightMode(uint8_t id) {
        _blId = id % 5;
        Preferences p;
        p.begin("sys_cfg", false);
        p.putUChar("bl_id", _blId);
        p.end();
        fadeBacklightTo(blLevelToPwm(_blId), 4);
    }

    void setSleepDim(bool sleeping) {
        if (sleeping) {
            uint8_t dimPwm = (blLevelToPwm(_blId) > 18) ? 18 : 8;
            fadeBacklightTo(dimPwm, 8);
        } else {
            fadeBacklightTo(blLevelToPwm(_blId), 5);
        }
    }

    void setRotationMode(uint8_t rot)
    {
        Preferences p;
        p.begin("sys_cfg", false);
        p.putUChar("rot", rot);
        p.end();
        if (_gfx) _gfx->setRotation(rot);
    }

    void setInvertMode(bool inv)
    {
        Preferences p;
        p.begin("sys_cfg", false);
        p.putBool("inv", inv);
        p.end();
        if (_gfx) _gfx->invertDisplay(inv);
    }

    Arduino_GFX* getCanvas() { return _gfx; }
    uint16_t* getBuffer() { return _fb; }
    void flush() { if (_gfx && _fb) { presentBuffer(_fb); } }
    int width()  const override { return DOOM_PANEL_W; }
    int height() const override { return DOOM_PANEL_H; }

private:

    void drawFpsToBuffer(int val)
    {
        static const uint8_t font3x5[10][5] = {
            {7,5,5,5,7}, {2,6,2,2,7}, {7,1,7,4,7}, {7,1,7,1,7}, {5,5,7,1,1},
            {7,4,7,1,7}, {7,4,7,5,7}, {7,1,2,2,2}, {7,5,7,5,7}, {7,5,7,1,7}
        };
        if (val > 99) val = 99;
        int d[2] = { val / 10, val % 10 };
        int startIdx = (d[0] == 0) ? 1 : 0;

        for (int y = 2; y < 9; y++)
            for (int x = 2; x < 13; x++)
                _fb[y * DOOM_PANEL_W + x] = 0x0000;

        int ox = 3;
        for (int n = startIdx; n < 2; n++)
        {
            int digit = d[n];
            for (int r = 0; r < 5; r++)
            {
                uint8_t rowBits = font3x5[digit][r];
                for (int c = 0; c < 3; c++)
                {
                    if (rowBits & (4 >> c))
                        _fb[(3 + r) * DOOM_PANEL_W + (ox + c)] = 0x07E0;
                }
            }
            ox += 4;
        }
    }

    void drawBatToBuffer(int pct)
    {
        // Мини-батарейка 9x5 без чёрного фона вокруг пипки: x = DOOM_PANEL_W - 11 .. DOOM_PANEL_W - 2, y = 2..6
        int x0 = DOOM_PANEL_W - 11;
        int y0 = 2;

        // Чёрная подложка строго внутри корпуса 8x5 (без заливки сверху и снизу от пипки)
        for (int y = y0; y < y0 + 5; y++)
            for (int x = x0; x < x0 + 8; x++)
                _fb[y * DOOM_PANEL_W + x] = 0x0000;

        uint16_t white = 0xFFFF;
        for (int x = x0; x < x0 + 8; x++) {
            _fb[y0 * DOOM_PANEL_W + x] = white;
            _fb[(y0 + 4) * DOOM_PANEL_W + x] = white;
        }
        for (int y = y0; y < y0 + 5; y++) {
            _fb[y * DOOM_PANEL_W + x0] = white;
            _fb[y * DOOM_PANEL_W + (x0 + 7)] = white;
        }
        // Тонкая белая пипка справа (1x3) без чёрного фона вокруг неё
        for (int y = y0 + 1; y < y0 + 4; y++) {
            _fb[y * DOOM_PANEL_W + (x0 + 8)] = white;
        }

        uint16_t col = 0x07E0;
        if (pct <= 20) col = 0xF800;
        else if (pct <= 50) col = 0xFFE0;

        int fillW = (pct * 6 + 50) / 100;
        if (fillW > 6) fillW = 6;
        if (fillW < 1 && pct > 0) fillW = 1;

        for (int y = y0 + 1; y < y0 + 4; y++)
            for (int x = x0 + 1; x < x0 + 1 + fillW; x++)
                _fb[y * DOOM_PANEL_W + x] = col;
    }

    Arduino_DataBus* _bus = nullptr;
    Arduino_GFX* _gfx = nullptr;
    uint16_t* _fb = nullptr;
};
