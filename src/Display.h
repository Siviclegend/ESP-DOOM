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

#define DOOM_PIN_BAT_ADC 2

class Display : public IDoomDisplay
{
    uint8_t _scrMode = 0;
    uint16_t* _fb2 = nullptr;
    volatile const uint16_t* _pendingBuf = nullptr;
    TaskHandle_t _dispTask = nullptr;

    static void displayWorkerTask(void* arg) {
        Display* self = (Display*)arg;
        while (true) {
            ulTaskNotifyTake(pdTRUE, portMAX_DELAY);
            const uint16_t* buf = (const uint16_t*)self->_pendingBuf;
            if (buf && self->_gfx) {
                if (self->_scrMode == 0) {
                    self->_gfx->draw16bitRGBBitmap(0, 0, buf, DOOM_PANEL_W, DOOM_PANEL_H);
                } else {
                    self->presentBuffer(buf);
                }
            }
            self->_pendingBuf = nullptr;
        }
    }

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

public:
    bool begin() override
    {
        if (DOOM_PIN_LCD_BLK >= 0)
        {
            pinMode(DOOM_PIN_LCD_BLK, OUTPUT);
            digitalWrite(DOOM_PIN_LCD_BLK, HIGH);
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
        sp.end();

        if (_scrMode == 0) {
            _gfx = new Arduino_ST7735(_bus, DOOM_PIN_LCD_RST, 3, false, 128, 160, 0, 0, 0, 0, false);
        } else if (_scrMode == 1) {
            _gfx = new Arduino_ST7735(_bus, DOOM_PIN_LCD_RST, 0, false, 128, 128, 0, 0, 0, 0, false);
        } else if (_scrMode == 2) {
            _gfx = new Arduino_ST7789(_bus, DOOM_PIN_LCD_RST, 0, true, 240, 240, 0, 0, 0, 0);
        } else {
            _gfx = new Arduino_ILI9341(_bus, DOOM_PIN_LCD_RST, 1, false);
        }

        if (!_gfx->begin(60000000))
            return false;

        _gfx->invertDisplay(_scrMode == 2);
        applyDisplaySettings();
        _gfx->fillScreen(0x0000);

        size_t fbBytes = DOOM_PANEL_W * DOOM_PANEL_H * sizeof(uint16_t);
        _fb = (uint16_t *)heap_caps_malloc(fbBytes, MALLOC_CAP_DMA | MALLOC_CAP_INTERNAL);
        if (!_fb) _fb = (uint16_t *)malloc(fbBytes);
        _fb2 = (uint16_t *)heap_caps_malloc(fbBytes, MALLOC_CAP_DMA | MALLOC_CAP_INTERNAL);
        if (!_fb2) _fb2 = (uint16_t *)malloc(fbBytes);

        if (_fb) memset(_fb, 0, fbBytes);
        if (_fb2) memset(_fb2, 0, fbBytes);
        if (_fb && _fb2 && !_dispTask) {
            xTaskCreatePinnedToCore(displayWorkerTask, "disp_dma", 3072, this, 2, &_dispTask, 0);
        }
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

        static uint32_t lastBatMs = 0;
        static int batPct = 100;

        frames++;
        uint32_t now = millis();
        if (now - lastFpsMs >= 1000)
        {
            fps = frames;
            frames = 0;
            lastFpsMs = now;
        }

        if (now - lastBatMs >= 2000 || lastBatMs == 0)
        {
            lastBatMs = now;
            // Усредняем 8 замеров в милливольтах (на делитель 1:2 умножаем на 2)
            uint32_t mvSum = 0;
            for (int i = 0; i < 8; i++) mvSum += analogReadMilliVolts(DOOM_PIN_BAT_ADC);
            float vBat = (mvSum / 8.0f) * 2.039f / 1000.0f;

            // Линейная шкала от 3.40 В (0%) до 4.18 В (100%)
            int pct = (int)((vBat - 3.40f) * 100.0f / (4.18f - 3.40f));
            if (pct < 0) pct = 0;
            if (pct > 100) pct = 100;
            batPct = pct;
        }

        drawFpsToBuffer(fps);
        drawBatToBuffer(batPct);
        if (_dispTask && _fb2) {
            while (_pendingBuf != nullptr) { taskYIELD(); }
            _pendingBuf = _fb;
            uint16_t* tmp = _fb; _fb = _fb2; _fb2 = tmp;
            xTaskNotifyGive(_dispTask);
        } else {
            if (_scrMode == 0) _gfx->draw16bitRGBBitmap(0, 0, _fb, DOOM_PANEL_W, DOOM_PANEL_H); else presentBuffer(_fb);
        }
    }

    void runFpsBenchmark(bool returnToMenu = false)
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
            uint16_t baseCol = (uint16_t)((totalFrames * 7) & 0xFFFF);
            for (int y = 0; y < DOOM_PANEL_H; y++)
            {
                uint16_t rowCol = baseCol ^ (y << 5);
                for (int x = 0; x < DOOM_PANEL_W; x++)
                    _fb[y * DOOM_PANEL_W + x] = rowCol + (x << 1);
            }

            delayMicroseconds(15); _gfx->draw16bitRGBBitmap(0, 0, _fb, DOOM_PANEL_W, DOOM_PANEL_H);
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

    String selectWadMenu(fs::FS &intFs, fs::FS* sdFs, bool &useSd)
    {
        struct WadItem { String path; String label; bool onSd; };
        std::vector<WadItem> wads;

        auto scanDir = [&](fs::FS &fs, bool isSd) {
            File root = fs.open("/");
            if (root && root.isDirectory()) {
                File f = root.openNextFile();
                while (f) {
                    if (!f.isDirectory()) {
                        String name = String(f.name());
                        if (!name.startsWith("/")) name = "/" + name;
                        String lower = name;
                        lower.toLowerCase();
                        if (lower.endsWith(".wad")) {
                            String tag = isSd ? "[SD] " : "[IN] ";
                            wads.push_back({name, tag + name.substring(1), isSd});
                        }
                    }
                    f = root.openNextFile();
                }
            }
        };

        if (sdFs) scanDir(*sdFs, true);
        scanDir(intFs, false);

        useSd = false;
        if (wads.empty()) return String(DOOM_WAD_PATH);
        if (wads.size() == 1) {
            useSd = wads[0].onSd;
            return wads[0].path;
        }


        int sel = 0;
        bool redraw = true;
        while (true)
        {
            if (redraw)
            {
                _gfx->fillScreen(0x0000);
                _gfx->fillRect(0, 0, DOOM_PANEL_W, 18, 0x8800);
                _gfx->setTextColor(0xFFFF);
                _gfx->setTextSize(1);
                _gfx->setCursor(10, 5);
                _gfx->print("SELECT GAME (.WAD)");

                for (size_t i = 0; i < wads.size() && i < 6; i++)
                {
                    int y = 24 + i * 16;
                    String label = wads[i].label;
                    if (label.startsWith("/")) label = label.substring(1);
                    if ((int)i == sel)
                    {
                        _gfx->fillRect(6, y - 2, DOOM_PANEL_W - 12, 13, 0x07E0);
                        _gfx->setTextColor(0x0000);
                    }
                    else
                    {
                        _gfx->setTextColor(0xFFFF);
                    }
                    _gfx->setCursor(10, y);
                    _gfx->print(label);
                }

                _gfx->setTextColor(0xBDF7);
                _gfx->setCursor(10, 116);
                _gfx->print("UP/DN: Move  A: Play");
                redraw = false;
            }

            if (digitalRead(DOOM_PIN_BTN_UP) == LOW)
            {
                sel = (sel - 1 + (int)wads.size()) % (int)wads.size();
                redraw = true;
                delay(180);
            }
            else if (digitalRead(DOOM_PIN_BTN_DOWN) == LOW)
            {
                sel = (sel + 1) % (int)wads.size();
                redraw = true;
                delay(180);
            }
            else if (digitalRead(DOOM_PIN_BTN_A) == LOW || digitalRead(DOOM_PIN_BTN_START) == LOW)
            {
                while (digitalRead(DOOM_PIN_BTN_A) == LOW || digitalRead(DOOM_PIN_BTN_START) == LOW) delay(10);
                _gfx->fillScreen(0x0000);
                useSd = wads[sel].onSd; return wads[sel].path;
            }
            delay(15);
        }
    }

    void checkBatteryGuard()
    {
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

        uint32_t mvSum = 0;
        for (int i = 0; i < 8; i++) mvSum += analogReadMilliVolts(DOOM_PIN_BAT_ADC);
        float vBat = (mvSum / 8.0f) * 2.039f / 1000.0f;
        int pct = (int)((vBat - 3.40f) * 100.0f / (4.18f - 3.40f));
        if (pct < 0) pct = 0;
        if (pct > 100) pct = 100;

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

            delayMicroseconds(15); _gfx->draw16bitRGBBitmap(0, 0, _fb, DOOM_PANEL_W, DOOM_PANEL_H);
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

    static void core0BurnTask(void* param)
    {
        volatile bool* running = (volatile bool*)param;
        volatile float acc = 1.0001f;
        while (*running)
        {
            for (int i = 1; i < 4000; i++) {
                acc = sinf(acc + i * 0.001f) * cosf(acc) + sqrtf((float)i);
            }
            vTaskDelay(1);
        }
        vTaskDelete(NULL);
    }

    void runFurmarkTest()
    {
        if (!_gfx || !_fb) return;

        float* zbuf = (float*)malloc(160 * 128 * sizeof(float));
        if (!zbuf) return;

        // Запускаем 100% стресс-нагрузку на ВТОРОМ ядре (Core 0)!
        volatile bool burnRunning = true;
        xTaskCreatePinnedToCore(core0BurnTask, "c0burn", 2048, (void*)&burnRunning, 1, NULL, 0);

        float A = 0.0f, B = 0.0f;
        const uint16_t furPal[12] = {
            0x2000, 0x4000, 0x6000, 0x8800, 0xB800, 0xE800,
            0xF940, 0xFB20, 0xFD00, 0xFEE0, 0xFFE0, 0xFFFF
        };

        uint32_t frames = 0, lastStatMs = millis();
        int curFps = 0;
        float smoothTemp = temperatureRead();
        float curBat = 0.0f;
        {
            uint32_t s = 0;
            for (int k = 0; k < 8; k++) s += analogReadMilliVolts(DOOM_PIN_BAT_ADC);
            curBat = (s / 8.0f) * 2.039f / 1000.0f;
        }

        char topStr[32];
        char botStr[36];
        snprintf(topStr, sizeof(topStr), "FURMARK 2-CORE  -- FPS");
        if (curBat > 1.5f) snprintf(botStr, sizeof(botStr), "T:%.1fC BAT:%.2fV B:EX", smoothTemp, curBat);
        else snprintf(botStr, sizeof(botStr), "T:%.1fC USB PWR   B:EX", smoothTemp);

        while (true)
        {
            if (digitalRead(DOOM_PIN_BTN_B) == LOW) {
                burnRunning = false;
                while (digitalRead(DOOM_PIN_BTN_B) == LOW) delay(15);
                delay(150);
                free(zbuf);
                _gfx->fillScreen(0x0000);
                return;
            }

            memset(_fb, 0, DOOM_PANEL_W * DOOM_PANEL_H * sizeof(uint16_t));
            for (int i = 0; i < 160 * 128; i++) zbuf[i] = 0.0f;

            float cosA = cosf(A), sinA = sinf(A);
            float cosB = cosf(B), sinB = sinf(B);

            // Повышенная плотность полигонов бублика для 100% загрузки Core 1
            for (float theta = 0.0f; theta < 6.283f; theta += 0.08f)
            {
                float costheta = cosf(theta), sintheta = sinf(theta);
                for (float phi = 0.0f; phi < 6.283f; phi += 0.03f)
                {
                    float cosphi = cosf(phi), sinphi = sinf(phi);
                    float circlex = 2.0f + costheta;
                    float circley = sintheta;

                    float x = circlex * (cosB * cosphi + sinA * sinB * sinphi) - circley * cosA * sinB;
                    float y = circlex * (sinB * cosphi - sinA * cosB * sinphi) + circley * cosA * cosB;
                    float z = 5.0f + cosA * circlex * sinphi + circley * sinA;
                    float ooz = 1.0f / z;

                    int xp = (int)(80.0f + 135.0f * ooz * x);
                    int yp = (int)(66.0f - 135.0f * ooz * y);

                    float L = cosphi * costheta * sinB - cosA * costheta * sinphi - sinA * sintheta + cosB * (cosA * sintheta - costheta * sinA * sinphi);
                    if (L > 0.0f && xp >= 0 && xp < 160 && yp >= 0 && yp < 128)
                    {
                        int idx = yp * 160 + xp;
                        if (ooz > zbuf[idx])
                        {
                            zbuf[idx] = ooz;
                            int lum = (int)(L * 8.0f);
                            if (lum < 0) lum = 0;
                            if (lum > 11) lum = 11;
                            _fb[idx] = furPal[lum];
                        }
                    }
                }
            }

            A += 0.09f;
            B += 0.05f;

            frames++;
            uint32_t now = millis();
            if (now - lastStatMs >= 1000)
            {
                curFps = frames;
                frames = 0;
                lastStatMs = now;

                // Сглаживание температуры по 8 замерам, чтобы цифры не прыгали
                float tSum = 0.0f;
                for (int k = 0; k < 8; k++) tSum += temperatureRead();
                smoothTemp = smoothTemp * 0.6f + (tSum / 8.0f) * 0.4f;

                uint32_t s = 0;
                for (int k = 0; k < 8; k++) s += analogReadMilliVolts(DOOM_PIN_BAT_ADC);
                curBat = (s / 8.0f) * 2.039f / 1000.0f;
                checkBatteryGuard();

                snprintf(topStr, sizeof(topStr), "FURMARK 2-CORE  %d FPS", curFps);
                if (curBat > 1.5f) snprintf(botStr, sizeof(botStr), "T:%.1fC BAT:%.2fV B:EX", smoothTemp, curBat);
                else snprintf(botStr, sizeof(botStr), "T:%.1fC USB PWR   B:EX", smoothTemp);
            }

            // Рисуем HUD прямо в буфер _fb ДО отправки на экран — 0% мигания!
            drawStrToFb(3, 3, topStr, 0x07E0);
            drawStrToFb(3, 120, botStr, 0xFFE0);

            delayMicroseconds(15); _gfx->draw16bitRGBBitmap(0, 0, _fb, DOOM_PANEL_W, DOOM_PANEL_H);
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

            delayMicroseconds(15); _gfx->draw16bitRGBBitmap(0, 0, _fb, DOOM_PANEL_W, DOOM_PANEL_H);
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
    void flush() { if (_gfx && _fb) delayMicroseconds(15); _gfx->draw16bitRGBBitmap(0, 0, _fb, DOOM_PANEL_W, DOOM_PANEL_H); }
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
