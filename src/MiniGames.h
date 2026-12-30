#include "SdManager.h"
#include "Achievements.h"
#include <IRremoteESP8266.h>
#include <IRsend.h>
#include <SD.h>
#pragma once
#include <Arduino.h>
#include <Preferences.h>
#include "Display.h"
#include "hw_conf.h"

class MiniGames {
public:
    static void drawHackIcon(Arduino_GFX* gfx, int idx, int cx, int cy, int scale, uint16_t col) {
        static const uint16_t icons[8][16] = {
            {0x07E0,0x1FF8,0x3FFC,0x7FFE,0x7FFE,0xFFFF,0xFFFF,0xE007,0xC003,0xC3C3,0xE7E7,0xFFFF,0x7DBE,0x3C3C,0x1FF8,0x07E0},
            {0x03C0,0x07E0,0x07E0,0x1FF8,0x3FFC,0x3FFC,0x0FF0,0x07E0,0x1FF8,0x3FFC,0x3FFC,0x0FF0,0x07E0,0x1FF8,0x1998,0x0000},
            {0x0000,0x03C0,0x03C0,0x03C0,0x03C0,0x0000,0x1E00,0x1E00,0x1F80,0x1F80,0x0000,0x07E0,0x07E0,0x0180,0x0180,0x0000},
            {0x0000,0x0030,0x0030,0x0000,0x0FE0,0x1FF0,0x1830,0x1800,0x1FF0,0x0FF8,0x0018,0x0018,0x1FF8,0x1FF0,0x0000,0x0000},
            {0xFFFE,0xFFFE,0x0000,0xDB6C,0xDB6C,0x0000,0x0180,0x0180,0x0000,0x0000,0x0000,0x0000,0x0000,0x07E0,0x0FF0,0x0000},
            {0x1248,0x1248,0x3FFC,0x7FFE,0x6006,0x6186,0x63C6,0x67E6,0x67E6,0x63C6,0x6186,0x6006,0x7FFE,0x3FFC,0x1248,0x1248},
            {0x0180,0x0990,0x1BD8,0x3FFC,0x7E7E,0x3C3C,0xF81F,0xF81F,0x3C3C,0x7E7E,0x3FFC,0x1BD8,0x0990,0x0180,0x0000,0x0000},
            {0x0180,0x0180,0x1998,0x3FFC,0x1FF8,0x3FFC,0x7CFE,0xF87F,0xF87F,0x7CFE,0x3FFC,0x1FF8,0x3FFC,0x1998,0x0180,0x0180}
        };
        int ox = cx - 8 * scale;
        int oy = cy - 8 * scale;
        for (int r = 0; r < 16; r++) {
            uint16_t row = icons[idx][r];
            for (int c = 0; c < 16; c++) {
                if (row & (1 << (15 - c))) {
                    if (scale == 1) gfx->drawPixel(ox + c, oy + r, col);
                    else gfx->fillRect(ox + c * scale, oy + r * scale, scale, scale, col);
                }
            }
        }
    }

    static void drawMiniFracText(Arduino_GFX* gfx, int x, int y, const char* s, uint16_t col) {
        static const struct { char c; uint8_t b[5]; } g[] = {
            {'T',{7,2,2,2,2}}, {'U',{5,5,5,5,7}}, {'R',{6,5,6,5,5}},
            {'E',{7,4,6,4,7}}, {'C',{7,4,4,4,7}}, {'O',{7,5,5,5,7}},
            {'0',{7,5,5,5,7}}, {'2',{7,1,7,4,7}}, {'4',{5,5,7,1,1}},
            {'7',{7,1,2,2,2}}, {'8',{7,5,7,5,7}},
            {'S',{7,4,7,1,7}}, {'D',{6,5,5,5,6}}
        };
        for (int i = 0; s[i]; i++) {
            const uint8_t* bm = nullptr;
            for (const auto& item : g) if (item.c == s[i]) { bm = item.b; break; }
            if (!bm) continue;
            for (int r = 0; r < 5; r++)
                for (int c = 0; c < 3; c++)
                    if (bm[r] & (4 >> c)) gfx->drawPixel(x + i * 4 + c, y + r, col);
        }
    }

    static uint8_t& sleepModeRef() {
        static bool init = false;
        static uint8_t val = 1; // 0:OFF, 1:10s, 2:15s, 3:20s, 4:25s, 5:30s
        if (!init) {
            Preferences p;
            p.begin("sys_cfg", true);
            val = p.getUChar("slp_id", 1) % 6;
            p.end();
            init = true;
        }
        return val;
    }

    static uint32_t getSleepTimeoutMs() {
        static const uint32_t ms[6] = {0, 10000, 15000, 20000, 25000, 30000};
        return ms[sleepModeRef() % 6];
    }

    static bool isAnyButtonHeld() {
        return (digitalRead(DOOM_PIN_BTN_LEFT) == LOW || digitalRead(DOOM_PIN_BTN_UP) == LOW ||
                digitalRead(DOOM_PIN_BTN_RIGHT) == LOW || digitalRead(DOOM_PIN_BTN_DOWN) == LOW ||
                digitalRead(DOOM_PIN_BTN_A) == LOW || digitalRead(DOOM_PIN_BTN_B) == LOW ||
                digitalRead(DOOM_PIN_BTN_START) == LOW || digitalRead(DOOM_PIN_BTN_SELECT) == LOW);
    }

    static void runIdleScreensaver(Display &disp) {
        auto* gfx = disp.getCanvas();
        const uint16_t cols[6] = {0x07E0, 0x07FF, 0xFFE0, 0xF800, 0xF81F, 0xFD20};
        int ci = 0;
        int bx = 24, by = 36, vx = 2, vy = 1;
        const int bw = 66, bh = 32;
        int prevX = bx, prevY = by;

        disp.setSleepDim(true);
        setCpuFrequencyMhz(80);
        gfx->fillScreen(0x0000);
        while (true) {
            disp.checkBatteryGuard();
            if (isAnyButtonHeld()) {
                delay(20);
                if (isAnyButtonHeld()) {
                    setCpuFrequencyMhz(240);
                    disp.setSleepDim(false);
                    while (isAnyButtonHeld()) delay(15);
                    delay(80);
                    return;
                }
            }

            gfx->fillRect(prevX, prevY, bw, bh, 0x0000);
            bx += vx; by += vy;
            bool bounced = false;
            if (bx <= 1 || bx + bw >= DOOM_PANEL_W - 1) { vx = -vx; bounced = true; }
            if (by <= 1 || by + bh >= DOOM_PANEL_H - 1) { vy = -vy; bounced = true; }
            if (bounced) ci = (ci + 1) % 6;

            uint16_t c = cols[ci];
            gfx->drawRoundRect(bx, by, bw, bh, 5, c);
            gfx->setTextSize(2);
            gfx->setTextColor(c);
            gfx->setCursor(bx + 15, by + 4);
            gfx->print("X99");
            gfx->setTextSize(1);
            gfx->setTextColor(0x9CD3);
            gfx->setCursor(bx + 9, by + 21);
            gfx->print("80MHz ECO");

            prevX = bx; prevY = by;
            delay(45);
        }
    }

    static void runTvBGone(Display &disp) {
        Achievements::unlock(TR_HACKER, &disp);
        Arduino_GFX* gfx = disp.getCanvas();
        uint16_t acc = getThemeAccent(), hdrBg = getThemeHeaderBg();
        IRsend irsend(DOOM_PIN_IR);
        irsend.begin();

        struct IrTarget { const char* brand; uint8_t proto; uint64_t code; };
        static const IrTarget tvCodes[] = {
            {"SONY 12B",     2, 0xA90},
            {"SONY 15B",     3, 0xA90},
            {"SONY 20B",     4, 0xA90},
            {"SONY OFF",     2, 0xF50},
            {"SAMSUNG 1",    1, 0xE0E040BF},
            {"SAMSUNG OFF",  1, 0xE0E019E6},
            {"LG / NEC 1",   0, 0x20DF10EF},
            {"LG OFF",       0, 0x20DFA35C},
            {"XIAOMI / MI",  0, 0x807F02FD},
            {"XIAOMI ALT",   0, 0x04FB4AB5},
            {"TCL / ROKU",   0, 0x57E3E817},
            {"TCL ALT",      0, 0xF00F48B7},
            {"HISENSE 1",    0, 0x00FDB04F},
            {"HISENSE 2",    0, 0x00BF00FF},
            {"HAIER 1",      0, 0x08F71FE0},
            {"HAIER 2",      0, 0x1818807F},
            {"SBER / YANDEX",0, 0x00FF00FF},
            {"DEXP / DNS",   0, 0x00FF48B7},
            {"DEXP ALT",     0, 0x40BF48B7},
            {"BBK",          0, 0x00FF02FD},
            {"SUPRA/MYSTERY",0, 0x00FF12ED},
            {"HYUNDAI/TELEF",0, 0x02FD48B7},
            {"PANASONIC",    5, 0x40040100BCBD},
            {"PHILIPS RC5",  6, 0x0C},
            {"PHILIPS NEC",  0, 0x00FF00FF},
            {"TOSHIBA",      0, 0x02FD48B7},
            {"SHARP",        7, 0x41A2},
            {"JVC",          0, 0xC5E8},
            {"GRUNDIG",      0, 0x00FF807F},
            {"VIZIO",        0, 0x20DF10EF}
        };
        static const IrTarget projCodes[] = {
            {"EPSON A1",     0, 0xC1AA09F6},
            {"EPSON A2",     0, 0xC1AA09F6},
            {"EPSON OFF",    0, 0xC1AA8976},
            {"BENQ A1",      0, 0x000C40BF},
            {"BENQ A2",      0, 0x000C40BF},
            {"BENQ OFF",     0, 0x000CC03F},
            {"ACER A1",      0, 0x10C8E11E},
            {"ACER A2",      0, 0x10C8E11E},
            {"OPTOMA A1",    0, 0x32CD02FD},
            {"OPTOMA A2",    0, 0x32CD02FD},
            {"VIEWSONIC 1",  0, 0xF70802FD},
            {"VIEWSONIC 2",  0, 0xF70802FD},
            {"NEC PROJ 1",   0, 0x18E710EF},
            {"NEC PROJ 2",   0, 0x18E710EF},
            {"SONY PRJ 15",  3, 0x540A},
            {"SONY PRJ 12",  2, 0xA90},
            {"PANASONIC P",  5, 0x40040100BCBD},
            {"HITACHI 1",    0, 0x50AF3EC1},
            {"HITACHI 2",    0, 0x50AF3EC1},
            {"VIVITEK 1",    0, 0x4CB340BF},
            {"VIVITEK 2",    0, 0x4CB340BF},
            {"INFOCUS",      0, 0x4EB122DD},
            {"CASIO PROJ",   0, 0x06F9807F},
            {"MITSUBISHI",   0, 0x00FF20DF},
            {"DELL PROJ",    0, 0x12ED20DF},
            {"LG PROJ",      0, 0x20DF10EF}
        };

        int mode = 0; // 0 = TV, 1 = PROJECTORS
        bool active = false, redraw = true;
        int idx = 0;

        while (true) {
            disp.checkBatteryGuard();
            const IrTarget* codes = (mode == 0) ? tvCodes : projCodes;
            const int TOTAL = (mode == 0) ? 30 : 26;

            if (redraw) {
                gfx->fillScreen(0x0000); gfx->fillRect(0, 0, DOOM_PANEL_W, 16, hdrBg);
                gfx->drawFastHLine(0, 16, DOOM_PANEL_W, acc);
                gfx->setTextColor(acc); gfx->setTextSize(1);
                gfx->setCursor(6, 4); gfx->print("TV-B-GONE (RMT)");
                disp.drawMiniBatteryOnGfx(true);

                // Переключатель ячеек [TV] / [PROJ]
                if (mode == 0) {
                    gfx->fillRoundRect(6, 20, 72, 14, 3, acc);
                    gfx->setTextColor(0x0000); gfx->setCursor(16, 23); gfx->print("< TV (30)");
                    gfx->drawRoundRect(82, 20, 72, 14, 3, 0x4208);
                    gfx->setTextColor(0x9CD3); gfx->setCursor(92, 23); gfx->print("PROJ (26)");
                } else {
                    gfx->drawRoundRect(6, 20, 72, 14, 3, 0x4208);
                    gfx->setTextColor(0x9CD3); gfx->setCursor(18, 23); gfx->print("TV (30)");
                    gfx->fillRoundRect(82, 20, 72, 14, 3, acc);
                    gfx->setTextColor(0x0000); gfx->setCursor(89, 23); gfx->print("PROJ (26)>");
                }

                gfx->drawRoundRect(6, 38, DOOM_PANEL_W - 12, 54, 4, active ? 0xF800 : acc);
                gfx->setTextColor(active ? 0xF800 : 0xFFFF); gfx->setCursor(14, 45);
                gfx->print(active ? "TRANSMITTING IR..." : (mode == 0 ? "MODE: TV BLAST" : "MODE: PROJECTORS"));

                gfx->setTextColor(acc); gfx->setCursor(14, 60);
                if (active) gfx->printf("[%d/%d] %s", idx + 1, TOTAL, codes[idx].brand);
                else gfx->print("L/R:MODE   A:BLAST");

                gfx->drawRect(14, 75, DOOM_PANEL_W - 28, 10, 0x4208);
                int fw = active ? ((DOOM_PANEL_W - 30) * (idx + 1)) / TOTAL : 0;
                if (fw > 0) gfx->fillRect(15, 76, fw, 8, 0xF800);

                gfx->setTextColor(0x9CD3); gfx->setCursor(6, 116);
                gfx->print(active ? "B:STOP" : "A:START         B:BACK");
                redraw = false;
            }

            if (!active && (digitalRead(DOOM_PIN_BTN_LEFT) == LOW || digitalRead(DOOM_PIN_BTN_RIGHT) == LOW)) {
                mode = 1 - mode;
                idx = 0;
                toneBeep(750, 25);
                redraw = true;
                delay(160);
            }

            if (digitalRead(DOOM_PIN_BTN_B) == LOW) {
                toneBeep(400, 30);
                while (digitalRead(DOOM_PIN_BTN_B) == LOW) delay(10);
                if (active) { active = false; idx = 0; redraw = true; delay(100); }
                else { delay(100); return; }
            }

            if (!active && (digitalRead(DOOM_PIN_BTN_A) == LOW || digitalRead(DOOM_PIN_BTN_START) == LOW)) {
                while (digitalRead(DOOM_PIN_BTN_A) == LOW || digitalRead(DOOM_PIN_BTN_START) == LOW) delay(10);
                active = true; idx = 0; redraw = true;
            }

            if (active) {
                uint8_t pr = codes[idx].proto;
                uint64_t cd = codes[idx].code;
                if (pr == 1) irsend.sendSAMSUNG(cd, 32, 2);
                else if (pr == 2) irsend.sendSony(cd, 12, 3);
                else if (pr == 3) irsend.sendSony(cd, 15, 3);
                else if (pr == 4) irsend.sendSony(cd, 20, 3);
                else if (pr == 5) irsend.sendPanasonic64(cd, 48, 2);
                else if (pr == 6) irsend.sendRC5(cd, 12, 2);
                else if (pr == 7) irsend.sendSharpRaw(cd, 15, 2);
                else irsend.sendNEC(cd, 32, 2);

                toneBeep(1200, 15);
                delay(mode == 1 ? 260 : 160);
                idx++;
                if (idx >= TOTAL) { active = false; idx = 0; toneBeep(600, 60); }
                redraw = true;
            }
            delay(15);
        }
    }

    static void runPowerMonitor(Display &disp) {
        Arduino_GFX* gfx = disp.getCanvas();
        uint16_t* fb = disp.getBuffer();
        uint16_t acc = getThemeAccent(), hdrBg = getThemeHeaderBg();
        const int GW = 148, GH = 56, GX = 6, GY = 22;
        float hist[GW];
        uint32_t mv0 = 0;
        for(int i=0;i<8;i++) mv0 += analogReadMilliVolts(DOOM_PIN_BAT_ADC);
        float vInit = (mv0/8.0f)*2.039f/1000.0f;
        for(int i=0;i<GW;i++) hist[i] = vInit;
        uint32_t lastS = 0;
        while(true) {
            disp.checkBatteryGuard();
            if(digitalRead(DOOM_PIN_BTN_B)==LOW) {
                toneBeep(400,30); while(digitalRead(DOOM_PIN_BTN_B)==LOW) delay(10); delay(100); return;
            }
            if(millis()-lastS >= 120) {
                lastS = millis();
                uint32_t mvSum = 0;
                for(int i=0;i<12;i++) mvSum += analogReadMilliVolts(DOOM_PIN_BAT_ADC);
                float vNow = (mvSum/12.0f)*2.039f/1000.0f;
                for(int i=0;i<GW-1;i++) hist[i] = hist[i+1];
                hist[GW-1] = vNow;
                memset(fb, 0, DOOM_PANEL_W*DOOM_PANEL_H*2);
                for(int y=0;y<16;y++) for(int x=0;x<DOOM_PANEL_W;x++) fb[y*DOOM_PANEL_W+x]=hdrBg;
                for(int x=0;x<DOOM_PANEL_W;x++) fb[16*DOOM_PANEL_W+x]=acc;
                for(int x=GX;x<GX+GW;x++) {
                    fb[GY*DOOM_PANEL_W+x]=0x4208; fb[(GY+GH)*DOOM_PANEL_W+x]=0x4208;
                    if(x%4==0) fb[(GY+GH/2)*DOOM_PANEL_W+x]=0x2104;
                }
                for(int y=GY;y<=GY+GH;y++) { fb[y*DOOM_PANEL_W+GX]=0x4208; fb[y*DOOM_PANEL_W+(GX+GW-1)]=0x4208; }
                auto vY = [&](float v)->int { if(v<3.2f)v=3.2f; if(v>4.25f)v=4.25f; return (GY+GH-2)-(int)(((v-3.2f)/1.05f)*(GH-4)); };
                for(int i=1;i<GW-1;i++) {
                    int y1=vY(hist[i-1]), y2=vY(hist[i]);
                    uint16_t c=(hist[i]>3.75f)?0x07E0:((hist[i]>3.45f)?0xFFE0:0xF800);
                    for(int yy=(y1<y2?y1:y2); yy<=(y1>y2?y1:y2); yy++) fb[yy*DOOM_PANEL_W+(GX+i)]=c;
                }
                disp.flush();
                int pct=(int)(((vNow-3.25f)/0.93f)*100.0f); if(pct<0)pct=0; if(pct>100)pct=100;
                uint32_t cpu=getCpuFrequencyMhz();
                float eh=(pct/100.0f)*((cpu>100)?4.5f:8.5f);
                gfx->setTextSize(1); gfx->setTextColor(acc); gfx->setCursor(6,4); gfx->print("POWER GRAPH");
                disp.drawMiniBatteryOnGfx(true);
                gfx->setTextColor(0xFFFF); gfx->setCursor(6,83); gfx->printf("BAT: %.2fV (%d%%) ~%dh%02dm", vNow, pct, (int)eh, (int)((eh-(int)eh)*60));
                gfx->setTextColor(0x9CD3); gfx->setCursor(6,95); gfx->printf("CPU: %luMHz  T:%.1fC", cpu, temperatureRead());
                gfx->setCursor(6,107); gfx->printf("RAM: %luK  PS:%luK", ESP.getFreeHeap()/1024, ESP.getFreePsram()/1024);
                gfx->setCursor(6,118); gfx->print("B:BACK");
            }
            delay(15);
        }
    }
    static void runTxtReader(Display &disp) {
        Arduino_GFX* gfx = disp.getCanvas();
        uint16_t acc = getThemeAccent(), hdrBg = getThemeHeaderBg();

        if (!sdEnabledRef() || SD.cardType() == CARD_NONE) {
            gfx->fillScreen(0x0000);
            gfx->fillRect(0, 0, DOOM_PANEL_W, 16, hdrBg);
            gfx->drawFastHLine(0, 16, DOOM_PANEL_W, acc);
            gfx->setTextColor(acc); gfx->setTextSize(1);
            gfx->setCursor(6, 4); gfx->print("TXT READER");
            gfx->setTextColor(0xF800); gfx->setCursor(16, 48); gfx->print("SD CARD NOT READY!");
            gfx->setTextColor(0x9CD3); gfx->setCursor(16, 62); gfx->print("ENABLE SD IN SETTINGS");
            gfx->setCursor(6, 116); gfx->print("B:BACK");
            while (digitalRead(DOOM_PIN_BTN_B) == HIGH) { disp.checkBatteryGuard(); delay(15); }
            while (digitalRead(DOOM_PIN_BTN_B) == LOW) delay(10);
            delay(100); return;
        }

        std::vector<String> files;
        File root = SD.open("/");
        if (root && root.isDirectory()) {
            File f = root.openNextFile();
            while (f) {
                if (!f.isDirectory()) {
                    String raw = String(f.name());
                    int sl = raw.lastIndexOf("/");
                    String base = (sl >= 0) ? raw.substring(sl + 1) : raw;
                    String low = base; low.toLowerCase();
                    if (!base.startsWith(".") && (low.endsWith(".txt") || low.endsWith(".md") || low.endsWith(".cfg"))) {
                        files.push_back("/" + base);
                    }
                }
                f = root.openNextFile();
            }
        }

        if (files.empty()) {
            gfx->fillScreen(0x0000);
            gfx->fillRect(0, 0, DOOM_PANEL_W, 16, hdrBg);
            gfx->drawFastHLine(0, 16, DOOM_PANEL_W, acc);
            gfx->setTextColor(acc); gfx->setTextSize(1);
            gfx->setCursor(6, 4); gfx->print("TXT READER");
            gfx->setTextColor(0xFFE0); gfx->setCursor(14, 48); gfx->print("NO .TXT FILES ON SD");
            gfx->setTextColor(0x9CD3); gfx->setCursor(14, 62); gfx->print("PUT .TXT IN SD ROOT");
            gfx->setCursor(6, 116); gfx->print("B:BACK");
            while (digitalRead(DOOM_PIN_BTN_B) == HIGH) { disp.checkBatteryGuard(); delay(15); }
            while (digitalRead(DOOM_PIN_BTN_B) == LOW) delay(10);
            delay(100); return;
        }

        int sel = 0, topIdx = 0;
        const int VISIBLE = 5;
        int total = (int)files.size();
        bool redraw = true;

        while (true) {
            disp.checkBatteryGuard();
            if (redraw) {
                gfx->fillScreen(0x0000);
                gfx->fillRect(0, 0, DOOM_PANEL_W, 16, hdrBg);
                gfx->drawFastHLine(0, 16, DOOM_PANEL_W, acc);
                gfx->setTextColor(acc); gfx->setTextSize(1);
                gfx->setCursor(6, 4); gfx->printf("TXT FILES (%d/%d)", sel + 1, total);
                disp.drawMiniBatteryOnGfx(true);

                if (sel < topIdx) topIdx = sel;
                if (sel >= topIdx + VISIBLE) topIdx = sel - VISIBLE + 1;

                for (int i = 0; i < VISIBLE && (topIdx + i) < total; i++) {
                    int idx = topIdx + i;
                    int y = 21 + i * 18;
                    if (idx == sel) {
                        gfx->fillRoundRect(5, y - 2, DOOM_PANEL_W - 16, 15, 4, acc);
                        gfx->setTextColor(0x0000);
                    } else {
                        gfx->drawRoundRect(5, y - 2, DOOM_PANEL_W - 16, 15, 4, 0x2104);
                        gfx->setTextColor(0xFFFF);
                    }
                    String nm = files[idx].substring(1);
                    if (nm.length() > 21) nm = nm.substring(0, 20) + "~";
                    gfx->setCursor(9, y + 2);
                    gfx->print(nm);
                }
                gfx->setTextColor(0x9CD3); gfx->setCursor(6, 116);
                gfx->print("A:READ          B:BACK");
                redraw = false;
            }

            if (digitalRead(DOOM_PIN_BTN_UP) == LOW) { sel = (sel - 1 + total) % total; redraw = true; delay(150); }
            else if (digitalRead(DOOM_PIN_BTN_DOWN) == LOW) { sel = (sel + 1) % total; redraw = true; delay(150); }
            else if (digitalRead(DOOM_PIN_BTN_B) == LOW) {
                while (digitalRead(DOOM_PIN_BTN_B) == LOW) delay(10);
                delay(100); return;
            } else if (digitalRead(DOOM_PIN_BTN_A) == LOW || digitalRead(DOOM_PIN_BTN_START) == LOW) {
                while (digitalRead(DOOM_PIN_BTN_A) == LOW || digitalRead(DOOM_PIN_BTN_START) == LOW) delay(10);
                File tf = SD.open(files[sel], FILE_READ);
                if (tf) {
                    size_t maxRead = tf.size() > 65535 ? 65535 : tf.size();
                    char* txtBuf = (char*)ps_malloc(maxRead + 16);
                    if (!txtBuf) txtBuf = (char*)malloc(maxRead + 16);
                    std::vector<uint16_t> lineStarts;
                    std::vector<uint8_t> lineLens;
                    if (txtBuf) {
                        size_t nRead = tf.read((uint8_t*)txtBuf, maxRead);
                        tf.close();
                        size_t curStart = 0;
                        uint8_t curLen = 0;
                        for (size_t k = 0; k < nRead; k++) {
                            char c = txtBuf[k];
                            if (c == '\r') {
                                if (curLen == 0) curStart = k + 1;
                                continue;
                            }
                            if (c == '\n') {
                                lineStarts.push_back((uint16_t)curStart);
                                lineLens.push_back(curLen);
                                curStart = k + 1;
                                curLen = 0;
                            } else {
                                if (curLen == 0) curStart = k;
                                curLen++;
                                if (curLen >= 24) {
                                    lineStarts.push_back((uint16_t)curStart);
                                    lineLens.push_back(curLen);
                                    curStart = k + 1;
                                    curLen = 0;
                                }
                            }
                        }
                        if (curLen > 0) {
                            lineStarts.push_back((uint16_t)curStart);
                            lineLens.push_back(curLen);
                        }
                    } else {
                        tf.close();
                    }

                    int totalLines = (int)lineStarts.size();
                    int lineOff = 0;
                    const int PAGE_LINES = 10;
                    int maxOff = totalLines - PAGE_LINES;
                    if (maxOff < 0) maxOff = 0;
                    bool rPage = true;
                    char lineTmp[28];

                    while (true) {
                        disp.checkBatteryGuard();
                        if (rPage) {
                            gfx->fillScreen(0x0000);
                            gfx->fillRect(0, 0, DOOM_PANEL_W, 14, hdrBg);
                            gfx->drawFastHLine(0, 14, DOOM_PANEL_W, acc);
                            gfx->setTextColor(acc); gfx->setTextSize(1);
                            String title = files[sel].substring(1);
                            if (title.length() > 16) title = title.substring(0, 15) + "~";
                            gfx->setCursor(4, 3); gfx->print(title);
                            gfx->setCursor(116, 3); gfx->printf("%d/%d", totalLines > 0 ? lineOff + 1 : 0, totalLines);

                            if (totalLines == 0) {
                                gfx->setTextColor(0xFFFF);
                                gfx->setCursor(4, 18);
                                gfx->print("(EMPTY FILE)");
                            } else {
                                for (int r = 0; r < PAGE_LINES && (lineOff + r) < totalLines; r++) {
                                    uint8_t l = lineLens[lineOff + r];
                                    if (l > 24) l = 24;
                                    memcpy(lineTmp, txtBuf + lineStarts[lineOff + r], l);
                                    lineTmp[l] = '\0';
                                    gfx->setTextColor(0xFFFF);
                                    gfx->setCursor(4, 18 + r * 10);
                                    gfx->print(lineTmp);
                                }
                            }
                            if (maxOff > 0) {
                                gfx->drawRect(DOOM_PANEL_W - 4, 16, 3, 100, 0x2104);
                                int bh = 100 / ((maxOff / PAGE_LINES) + 2);
                                if (bh < 8) bh = 8;
                                int by = 16 + (lineOff * (100 - bh)) / maxOff;
                                gfx->fillRect(DOOM_PANEL_W - 4, by, 3, bh, acc);
                            }
                            gfx->setTextColor(0x9CD3); gfx->setCursor(4, 120);
                            gfx->print("U/D:LINE L/R:PG B:EXIT");
                            rPage = false;
                        }
                        if (digitalRead(DOOM_PIN_BTN_UP) == LOW) {
                            if (lineOff > 0) { lineOff--; rPage = true; } delay(90);
                        } else if (digitalRead(DOOM_PIN_BTN_DOWN) == LOW) {
                            if (lineOff < maxOff) { lineOff++; rPage = true; } delay(90);
                        } else if (digitalRead(DOOM_PIN_BTN_LEFT) == LOW) {
                            lineOff -= PAGE_LINES; if (lineOff < 0) lineOff = 0; rPage = true; delay(140);
                        } else if (digitalRead(DOOM_PIN_BTN_RIGHT) == LOW) {
                            lineOff += PAGE_LINES; if (lineOff > maxOff) lineOff = maxOff; rPage = true; delay(140);
                        } else if (digitalRead(DOOM_PIN_BTN_B) == LOW) {
                            while (digitalRead(DOOM_PIN_BTN_B) == LOW) delay(10);
                            delay(100); break;
                        }
                        delay(15);
                    }
                    if (txtBuf) free(txtBuf);
                }
                redraw = true;
            }
            delay(15);
        }
    }

    static void showAboutScreen(Display &disp) {
        Arduino_GFX* gfx = disp.getCanvas();
        uint16_t acc = getThemeAccent(), hdrBg = getThemeHeaderBg();
        bool redraw = true; uint32_t lastT = 0;
        while(true) {
            disp.checkBatteryGuard();
            if(redraw || millis()-lastT>1000) {
                lastT = millis();
                gfx->fillScreen(0x0000); gfx->fillRect(0,0,DOOM_PANEL_W,16,hdrBg);
                gfx->drawFastHLine(0,16,DOOM_PANEL_W,acc);
                gfx->setTextColor(acc); gfx->setTextSize(1); gfx->setCursor(6,4); gfx->print("ABOUT / SYSTEM");
                disp.drawMiniBatteryOnGfx(true);
                gfx->drawRoundRect(5,20,DOOM_PANEL_W-10,26,4,acc);
                gfx->setTextColor(0xFFFF); gfx->setCursor(10,24); gfx->print("ESP-DOOM POCKET ED.");
                gfx->setTextColor(acc); gfx->setCursor(10,35); gfx->print("FW v1.0   by Siviclegend");
                gfx->drawRoundRect(5,49,DOOM_PANEL_W-10,62,4,0x2104);
                gfx->setTextColor(0x9CD3);
                gfx->setCursor(10,54); gfx->printf("MCU : ESP32-S3 @ %luMHz", getCpuFrequencyMhz());
                gfx->setCursor(10,65); gfx->print("MEM : 16M FL / 8M PSRAM");
                gfx->setCursor(10,76); gfx->printf("FREE: %luK SRAM / %luK PS", ESP.getFreeHeap()/1024, ESP.getFreePsram()/1024);
                gfx->setCursor(10,87); gfx->print("BUS : HSPI 80M + FSPI SD");
                uint32_t up = millis()/1000;
                gfx->setCursor(10,98); gfx->printf("TEMP: %.1fC  UP: %lum %lus", temperatureRead(), up/60, up%60);
                gfx->setCursor(6,116); gfx->print("B:BACK");
                redraw = false;
            }
            if(digitalRead(DOOM_PIN_BTN_B)==LOW) { toneBeep(400,30); while(digitalRead(DOOM_PIN_BTN_B)==LOW) delay(10); delay(120); return; }
            delay(15);
        }
    }
    static void runArcadeLoop(Display &disp) {
        setCpuFrequencyMhz(240);
        if (DOOM_PIN_AUDIO >= 0) { ledcAttach(DOOM_PIN_AUDIO, 1000, 8); ledcWrite(DOOM_PIN_AUDIO, 0); }

        const char* titles[] = {"DOOM 3D", "RACER", "TETRIS", "SNAKE", "ARKANOID", "BENCHMARK", "SETTINGS", "MINES"};
        const char* subs[]   = {"ID TECH 1 ENGINE", "HIGHWAY ARCADE", "CLASSIC BLOCKS", "RETRO NIBBLES", "BRICK BREAKER", "HW & STRESS TOOLS", "DISPLAY & SYSTEM", "CLASSIC MINESWEEPER"};
        const uint16_t accents[] = {0xF800, 0x05FF, 0xFFE0, 0x07E0, 0xFD20, 0x07FF, 0xF81F, 0xF800};
        const int COUNT = 8;

        int sel = 0;
        while (true) {
            int choice = -1;
            bool redraw = true;
            bool headerDrawn = false;
            uint32_t lastHudMs = 0;
            uint32_t lastActiveMs = millis();

            while (choice < 0) {
                if (digitalRead(DOOM_PIN_BTN_SELECT)==LOW && digitalRead(DOOM_PIN_BTN_B)==LOW &&
                    (digitalRead(DOOM_PIN_BTN_RIGHT)==LOW || digitalRead(DOOM_PIN_BTN_UP)==LOW)) {
                    delay(40);
                    if (digitalRead(DOOM_PIN_BTN_SELECT)==LOW && digitalRead(DOOM_PIN_BTN_B)==LOW &&
                        (digitalRead(DOOM_PIN_BTN_RIGHT)==LOW || digitalRead(DOOM_PIN_BTN_UP)==LOW)) {
                        toneBeep(1200,40); delay(50); toneBeep(1500,60);
                        while (digitalRead(DOOM_PIN_BTN_SELECT)==LOW || digitalRead(DOOM_PIN_BTN_B)==LOW ||
                               digitalRead(DOOM_PIN_BTN_RIGHT)==LOW || digitalRead(DOOM_PIN_BTN_UP)==LOW) delay(10);
                        runTvBGone(disp); redraw=true; headerDrawn=false; lastActiveMs=millis(); continue;
                    }
                }
                disp.checkBatteryGuard();
                uint32_t now = millis();
                if (!redraw && now - lastHudMs >= 2000) {
                    disp.drawMiniBatteryOnGfx(true);
                    lastHudMs = now;
                }
                if (redraw) {
                    auto* gfx = disp.getCanvas();
                    if (!headerDrawn) {
                        gfx->fillScreen(0x0000);
                        gfx->fillRect(0, 0, DOOM_PANEL_W, 17, 0x10A2);
                        gfx->drawFastHLine(0, 17, DOOM_PANEL_W, 0x4208);
                        gfx->setTextSize(1);
                        gfx->setTextColor(0x07E0);
                        gfx->setCursor(4, 5);
                        gfx->print("ESP-DOOM");

                        Preferences sp;
                        sp.begin("sys_cfg", true);
                        uint8_t sId = sp.getUChar("spi_id", 1) % 3;
                        sp.end();
                        const char* topCodes[3] = {"TUR", "ECO", "UECO"};
                        const char* botCodes[3] = {"80", "40", "27"};
                        const char* tStr = topCodes[perfModeRef() % 3];
                        const char* bStr = botCodes[sId];
                        int topW = (int)strlen(tStr) * 4 - 1;
                        int botW = (int)strlen(bStr) * 4 - 1;
                        int lineW = (topW > botW ? topW : botW) + 2;
                        int fx = 58;

                        drawMiniFracText(gfx, fx + (lineW - topW) / 2, 2, tStr, 0xFFE0);
                        gfx->drawFastHLine(fx, 8, lineW, 0xFFE0);
                        drawMiniFracText(gfx, fx + (lineW - botW) / 2, 10, bStr, 0x07FF);

                        if (SD.cardType() != CARD_NONE) {
                            gfx->drawRoundRect(84, 4, 11, 9, 2, 0x05FF);
                            drawMiniFracText(gfx, 86, 6, "SD", 0x05FF);
                        }
                        disp.drawMiniBatteryOnGfx(true);
                        headerDrawn = true;
                    } else {
                        gfx->fillRect(0, 18, DOOM_PANEL_W, DOOM_PANEL_H - 18, 0x0000);
                    }

                    int prevIdx = (sel + COUNT - 1) % COUNT;
                    int nextIdx = (sel + 1) % COUNT;

                    gfx->drawRoundRect(4, 34, 34, 38, 5, 0x4208);
                    drawHackIcon(gfx, prevIdx, 21, 53, 1, 0x7BEF);

                    gfx->drawRoundRect(122, 34, 34, 38, 5, 0x4208);
                    drawHackIcon(gfx, nextIdx, 139, 53, 1, 0x7BEF);

                    gfx->setTextColor(0xFFFF);
                    gfx->setCursor(1, 22); gfx->print("<");
                    gfx->setCursor(153, 22); gfx->print(">");

                    uint16_t acc = accents[sel];
                    gfx->fillRoundRect(46, 22, 68, 58, 8, 0x0841);
                    gfx->drawRoundRect(46, 22, 68, 58, 8, acc);
                    gfx->drawRoundRect(47, 23, 66, 56, 7, acc);
                    drawHackIcon(gfx, sel, 80, 51, 2, acc);

                    int dotsW = COUNT * 8;
                    int dotX0 = (DOOM_PANEL_W - dotsW) / 2 + 2;
                    for (int i = 0; i < COUNT; i++) {
                        if (i == sel) gfx->fillRoundRect(dotX0 + i * 8 - 1, 84, 6, 4, 2, acc);
                        else gfx->fillCircle(dotX0 + i * 8 + 1, 86, 1, 0x5AEB);
                    }

                    int titleW = strlen(titles[sel]) * 12;
                    gfx->setTextSize(2);
                    gfx->setTextColor(0xFFFF);
                    gfx->setCursor((DOOM_PANEL_W - titleW) / 2, 93);
                    gfx->print(titles[sel]);

                    int subW = strlen(subs[sel]) * 6;
                    gfx->setTextSize(1);
                    gfx->setTextColor(acc);
                    gfx->setCursor((DOOM_PANEL_W - subW) / 2, 113);
                    gfx->print(subs[sel]);

                    redraw = false;
                    lastHudMs = now;
                }

                if (isAnyButtonHeld()) {
                    lastActiveMs = now;
                } else {
                    uint32_t slpMs = getSleepTimeoutMs();
                    if (slpMs > 0 && (now - lastActiveMs >= slpMs)) {
                        runIdleScreensaver(disp);
                        lastActiveMs = millis();
                        headerDrawn = false;
                        redraw = true;
                        continue;
                    }
                }

                if (digitalRead(DOOM_PIN_BTN_LEFT) == LOW || digitalRead(DOOM_PIN_BTN_UP) == LOW) {
                    sel = (sel + COUNT - 1) % COUNT;
                    toneBeep(620, 22);
                    redraw = true;
                    delay(150);
                } else if (digitalRead(DOOM_PIN_BTN_RIGHT) == LOW || digitalRead(DOOM_PIN_BTN_DOWN) == LOW) {
                    sel = (sel + 1) % COUNT;
                    toneBeep(540, 22);
                    redraw = true;
                    delay(150);
                } else if (digitalRead(DOOM_PIN_BTN_A) == LOW || digitalRead(DOOM_PIN_BTN_START) == LOW) {
                    toneBeep(920, 45);
                    while (digitalRead(DOOM_PIN_BTN_A) == LOW || digitalRead(DOOM_PIN_BTN_START) == LOW) delay(10);
                    choice = sel;
                }
                delay(15);
            }

            if (choice == 0) {
                if (DOOM_PIN_AUDIO >= 0) { ledcWrite(DOOM_PIN_AUDIO, 0); ledcDetach(DOOM_PIN_AUDIO); }
                setCpuFrequencyMhz(perfModeRef() == 2 ? 80 : 240);
                disp.getCanvas()->fillScreen(0x0000);
                return;
            } else if (choice == 1) playRacer(disp);
            else if (choice == 2) playTetris(disp);
            else if (choice == 3) playSnake(disp);
            else if (choice == 4) playArkanoid(disp);
            else if (choice == 5) showBenchmarkMenu(disp);
            else if (choice == 6) showSettingsMenu(disp);
            else if (choice == 7) playMinesweeper(disp);
        }
    }

    static uint8_t& themeIndexRef() {
        static bool init = false;
        static uint8_t idx = 0; // 0:CYAN, 1:GREEN, 2:AMBER, 3:CRIMSON, 4:PURPLE
        if (!init) {
            Preferences p;
            p.begin("sys_cfg", true);
            idx = p.getUChar("thm", 0) % 5;
            p.end();
            init = true;
        }
        return idx;
    }

    static void cycleThemeIndex() {
        uint8_t& idx = themeIndexRef();
        idx = (idx + 1) % 5;
        Preferences p;
        p.begin("sys_cfg", false);
        p.putUChar("thm", idx);
        p.end();
    }

    static uint16_t getThemeAccent() {
        static const uint16_t cols[5] = {0x07FF, 0x07E0, 0xFD20, 0xF800, 0xF81F};
        return cols[themeIndexRef() % 5];
    }

    static uint16_t getThemeHeaderBg() {
        static const uint16_t bgs[5] = {0x0861, 0x0200, 0x4100, 0x4000, 0x4008};
        return bgs[themeIndexRef() % 5];
    }

    static const char* getThemeName() {
        static const char* names[5] = {"CYAN", "GREEN", "AMBER", "CRIMSON", "PURPLE"};
        return names[themeIndexRef() % 5];
    }

    static uint8_t& perfModeRef() {
        static bool init = false;
        static uint8_t val = 0; // 0: TURBO 240M, 1: ECO 80/240, 2: ULTRA ECO 80M
        if (!init) {
            Preferences p;
            p.begin("sys_cfg", true);
            val = p.getUChar("perf_m", 0) % 3;
            p.end();
            init = true;
        }
        return val;
    }

    static bool& sdEnabledRef() {
        static bool init = false;
        static bool val = false; // false = SD отключена, true = SD включена
        if (!init) {
            Preferences p;
            p.begin("sys_cfg", true);
            val = p.getBool("sd_en", false);
            p.end();
            init = true;
        }
        return val;
    }

    static int selectOptionPopup(Display &disp, const char* title, const char* const* items, int count, int curSel) {
        auto* gfx = disp.getCanvas();
        int sel = curSel % count;
        bool redraw = true;
        int boxW = 152;
        int boxH = 18 + count * 14;
        int boxX = (DOOM_PANEL_W - boxW) / 2;
        int boxY = (DOOM_PANEL_H - boxH) / 2;

        while (true) {
            disp.checkBatteryGuard();
            if (redraw) {
                uint16_t acc = getThemeAccent();
                uint16_t hdrBg = getThemeHeaderBg();
                gfx->fillRect(boxX - 2, boxY - 2, boxW + 4, boxH + 4, 0x0000);
                gfx->drawRect(boxX - 1, boxY - 1, boxW + 2, boxH + 2, acc);
                gfx->fillRect(boxX, boxY, boxW, 13, hdrBg);
                gfx->drawFastHLine(boxX, boxY + 13, boxW, acc);
                gfx->setTextColor(acc); gfx->setTextSize(1);
                gfx->setCursor(boxX + 5, boxY + 3);
                gfx->print(title);

                for (int i = 0; i < count; i++) {
                    int iy = boxY + 16 + i * 14;
                    if (i == sel) {
                        gfx->fillRoundRect(boxX + 4, iy - 1, boxW - 8, 13, 3, acc);
                        gfx->setTextColor(0x0000);
                        gfx->setCursor(boxX + 7, iy + 2);
                        gfx->print(">");
                        gfx->print(items[i]);
                    } else {
                        gfx->fillRect(boxX + 4, iy - 1, boxW - 8, 13, 0x0000);
                        gfx->setTextColor(0xFFFF);
                        gfx->setCursor(boxX + 13, iy + 2);
                        gfx->print(items[i]);
                    }
                }
                redraw = false;
            }

            if (digitalRead(DOOM_PIN_BTN_UP) == LOW) {
                sel = (sel + count - 1) % count; toneBeep(620, 20); redraw = true; delay(140);
            } else if (digitalRead(DOOM_PIN_BTN_DOWN) == LOW) {
                sel = (sel + 1) % count; toneBeep(520, 20); redraw = true; delay(140);
            } else if (digitalRead(DOOM_PIN_BTN_B) == LOW) {
                toneBeep(400, 25);
                while (digitalRead(DOOM_PIN_BTN_B) == LOW) delay(10);
                return -1;
            } else if (digitalRead(DOOM_PIN_BTN_A) == LOW || digitalRead(DOOM_PIN_BTN_START) == LOW) {
                toneBeep(960, 35);
                while (digitalRead(DOOM_PIN_BTN_A) == LOW || digitalRead(DOOM_PIN_BTN_START) == LOW) delay(10);
                return sel;
            }
            delay(15);
        }
    }

    static void showSettingsMenu(Display &disp) {
        auto* gfx = disp.getCanvas();
        Preferences p;
        p.begin("sys_cfg", true);
        uint8_t rot = p.getUChar("rot", 1);
        bool inv = p.getBool("inv", false);
        uint8_t scrId = p.getUChar("scr_id", 0) % 4;
        uint8_t spiId = p.getUChar("spi_id", 1) % 3;
        p.end();

        const char* scrNames[4] = {"160x128", "128x128", "240x240", "320x240"};
        const char* spiNames[3] = {"80 MHz (OC)", "40 MHz", "27 MHz"};
        const char* perfNames[3] = {"TURBO 240M", "ECO 80/240", "ULTRA ECO"};
        const char* sleepNames[6] = {"OFF", "10s", "15s", "20s", "25s", "30s"};
        int sel = 0;
        int topIdx = 0;
        const int SET_COUNT = 15;
        const int VISIBLE = 5;
        bool redraw = true;
        bool resetDone = false;

        while (true) {
            disp.checkBatteryGuard();
            if (redraw) {
                uint16_t acc = getThemeAccent();
                uint16_t hdrBg = getThemeHeaderBg();

                gfx->fillScreen(0x0000);
                gfx->fillRect(0, 0, DOOM_PANEL_W, 16, hdrBg);
                gfx->drawFastHLine(0, 16, DOOM_PANEL_W, acc);
                gfx->setTextColor(acc); gfx->setTextSize(1);
                gfx->setCursor(6, 4); gfx->print("SYSTEM / SETTINGS");
                disp.drawMiniBatteryOnGfx(true);

                char rows[15][26];
                snprintf(rows[0], 26, "PERF     : %s", perfNames[perfModeRef() % 3]);
                snprintf(rows[1], 26, "SLEEP    : %s", sleepNames[sleepModeRef() % 6]);
                static const char* blNames[5] = {"20% (NIGHT)", "40% (LOW)", "60% (MED)", "80% (HIGH)", "100% (MAX)"};
                snprintf(rows[2], 26, "SPI CLK  : %s", spiNames[spiId]);
                snprintf(rows[3], 26, "BRIGHT   : %s", blNames[disp.getBacklightId() % 5]);
                snprintf(rows[4], 26, "SD CARD  : %s", sdEnabledRef() ? "ON (SPI)" : "OFF");
                snprintf(rows[5], 26, "SD READER");
                snprintf(rows[6], 26, "THEME    : %s", getThemeName());
                snprintf(rows[7], 26, "DISPLAY  : %s", scrNames[scrId]);
                snprintf(rows[8], 26, "ROTATION : %s", (rot == 1) ? "0 DEG" : "180 DEG");
                snprintf(rows[9], 26, "INVERT   : %s", inv ? "ON" : "OFF");
                snprintf(rows[10], 26, "UI SOUND : %s", soundStateRef() ? "ON" : "OFF");
                snprintf(rows[11], 26, "%s", resetDone ? "RECORDS  : CLEARED!" : "RESET HIGH SCORES");
                snprintf(rows[12], 26, "TROPHIES (%d/%d)", Achievements::unlockedCount(), TR_COUNT);
                snprintf(rows[13], 26, "ABOUT CONSOLE");
                snprintf(rows[14], 26, "BACK");

                if (sel < topIdx) topIdx = sel;
                if (sel >= topIdx + VISIBLE) topIdx = sel - VISIBLE + 1;

                for (int i = 0; i < VISIBLE; i++) {
                    int idx = topIdx + i;
                    int y = 21 + i * 18;
                    if (idx == sel) {
                        gfx->fillRoundRect(6, y - 2, DOOM_PANEL_W - 18, 15, 4, acc);
                        gfx->setTextColor(0x0000);
                        gfx->setCursor(11, y + 2);
                        gfx->print("> ");
                        gfx->print(rows[idx]);
                    } else {
                        gfx->drawRoundRect(6, y - 2, DOOM_PANEL_W - 18, 15, 4, 0x2104);
                        gfx->setTextColor(0xFFFF);
                        gfx->setCursor(13, y + 2);
                        gfx->print(rows[idx]);
                    }
                }

                gfx->drawRect(DOOM_PANEL_W - 8, 20, 4, 90, 0x4208);
                int barH = 90 / SET_COUNT;
                int barY = 20 + (sel * (90 - barH)) / (SET_COUNT - 1);
                gfx->fillRect(DOOM_PANEL_W - 8, barY, 4, barH, acc);

                gfx->setTextColor(0x9CD3); gfx->setCursor(8, 116);
                gfx->print("A:CHANGE        B:BACK");
                redraw = false;
            }

            if (digitalRead(DOOM_PIN_BTN_UP) == LOW) {
                sel = (sel + SET_COUNT - 1) % SET_COUNT; toneBeep(600, 22); redraw = true; delay(150);
            } else if (digitalRead(DOOM_PIN_BTN_DOWN) == LOW) {
                sel = (sel + 1) % SET_COUNT; toneBeep(500, 22); redraw = true; delay(150);
            } else if (digitalRead(DOOM_PIN_BTN_B) == LOW) {
                toneBeep(400, 30);
                while (digitalRead(DOOM_PIN_BTN_B) == LOW) delay(10);
                return;
            } else if (digitalRead(DOOM_PIN_BTN_A) == LOW || digitalRead(DOOM_PIN_BTN_START) == LOW) {
                while (digitalRead(DOOM_PIN_BTN_A) == LOW || digitalRead(DOOM_PIN_BTN_START) == LOW) delay(10);
                if (sel == 0) {
                    int picked = selectOptionPopup(disp, "SELECT PERF MODE", perfNames, 3, perfModeRef() % 3);
                    if (picked >= 0) {
                        uint8_t& pm = perfModeRef(); pm = (uint8_t)picked;
                        Preferences sp; sp.begin("sys_cfg", false); sp.putUChar("perf_m", pm); sp.end();
                        setCpuFrequencyMhz(pm == 0 ? 240 : 80);
                    }
                    redraw = true;
                } else if (sel == 1) {
                    int picked = selectOptionPopup(disp, "SELECT AUTO SLEEP", sleepNames, 6, sleepModeRef() % 6);
                    if (picked >= 0) {
                        uint8_t& sm = sleepModeRef(); sm = (uint8_t)picked;
                        Preferences sp; sp.begin("sys_cfg", false); sp.putUChar("slp_id", sm); sp.end();
                    }
                    redraw = true;
                } else if (sel == 2) {
                    int picked = selectOptionPopup(disp, "SELECT SPI CLOCK", spiNames, 3, spiId);
                    if (picked >= 0 && picked != spiId) {
                        spiId = (uint8_t)picked;
                        disp.setSpiClockMode(spiId);
                    }
                    redraw = true;
                } else if (sel == 3) {
                    static const char* blNames[5] = {"20% (NIGHT)", "40% (LOW)", "60% (MED)", "80% (HIGH)", "100% (MAX)"};
                    int picked = selectOptionPopup(disp, "SELECT BRIGHTNESS", blNames, 5, disp.getBacklightId() % 5);
                    if (picked >= 0) { disp.setBacklightMode((uint8_t)picked); toneBeep(960, 35); }
                    redraw = true;
                } else if (sel == 4) {
                    bool& sdOn = sdEnabledRef(); sdOn = !sdOn;
                    Preferences sp; sp.begin("sys_cfg", false); sp.putBool("sd_en", sdOn); sp.end();
                    toneBeep(940, 35); redraw = true;
                } else if (sel == 5) {
                    toneBeep(880, 35);
                    SdManager::runExplorer(disp, sdEnabledRef(), getThemeAccent(), getThemeHeaderBg());
                    redraw = true; delay(100);
                } else if (sel == 6) {
                    cycleThemeIndex(); toneBeep(980, 35); redraw = true;
                } else if (sel == 7) {
                    int picked = selectOptionPopup(disp, "SELECT DISPLAY", scrNames, 4, scrId);
                    if (picked >= 0 && picked != scrId) {
                        scrId = (uint8_t)picked;
                        Preferences sp; sp.begin("sys_cfg", false); sp.putUChar("scr_id", scrId); sp.end();
                        gfx->fillScreen(0x0000);
                        gfx->setTextColor(0x07E0); gfx->setCursor(18, 52);
                        gfx->printf("DISPLAY: %s", scrNames[scrId]);
                        gfx->setTextColor(0xFFFF); gfx->setCursor(28, 68);
                        gfx->print("REBOOTING...");
                        delay(600);
                        ESP.restart();
                    }
                    redraw = true;
                } else if (sel == 8) { rot = (rot == 1) ? 3 : 1; disp.setRotationMode(rot); toneBeep(880, 40); redraw = true; }
                else if (sel == 9) { inv = !inv; disp.setInvertMode(inv); toneBeep(880, 40); redraw = true; }
                else if (sel == 10) { toggleSoundEnabled(); toneBeep(880, 40); redraw = true; }
                else if (sel == 11) { Preferences gp; gp.begin("arcade", false); gp.clear(); gp.end(); resetDone = true; toneBeep(440, 80); redraw = true; }
                else if (sel == 12) { toneBeep(880, 35); Achievements::showTrophiesScreen(disp, getThemeAccent(), getThemeHeaderBg()); redraw = true; delay(120); }
                else if (sel == 13) { toneBeep(880, 35); showAboutScreen(disp); redraw = true; delay(120); }
                else { toneBeep(400, 30); return; }
            }
            delay(15);
        }
    }

    static void showBenchmarkMenu(Display &disp) {
        auto* gfx = disp.getCanvas();
        const char* subItems[] = {"HW BENCHMARK", "PAD & AUDIO", "FURMARK 3D", "SOUND DEMO", "POWER GRAPH", "BACK"};
        const int SUB_COUNT = 6;
        const int VISIBLE = 5;
        int topIdx = 0;
        int sel = 0;
        bool redraw = true;

        while (true) {
            disp.checkBatteryGuard();
            if (redraw) {
                gfx->fillScreen(0x0000);
                uint16_t acc = getThemeAccent();
                gfx->fillRect(0, 0, DOOM_PANEL_W, 16, getThemeHeaderBg());
                gfx->drawFastHLine(0, 16, DOOM_PANEL_W, acc);
                gfx->setTextColor(acc); gfx->setTextSize(1);
                gfx->setCursor(6, 4); gfx->print("SYSTEM / BENCHMARK");
                disp.drawMiniBatteryOnGfx(true);

                if (sel < topIdx) topIdx = sel;
                if (sel >= topIdx + VISIBLE) topIdx = sel - VISIBLE + 1;
                for (int i = 0; i < VISIBLE; i++) {
                    int idx = topIdx + i;
                    int y = 21 + i * 18;
                    if (idx == sel) {
                        gfx->fillRoundRect(6, y - 2, DOOM_PANEL_W - 18, 15, 4, acc);
                        gfx->setTextColor(0x0000);
                        gfx->setCursor(11, y + 2);
                        gfx->print("> ");
                        gfx->print(subItems[idx]);
                    } else {
                        gfx->drawRoundRect(6, y - 2, DOOM_PANEL_W - 18, 15, 4, 0x2104);
                        gfx->setTextColor(0xFFFF);
                        gfx->setCursor(13, y + 2);
                        gfx->print(subItems[idx]);
                    }
                }

                gfx->drawRect(DOOM_PANEL_W - 8, 20, 4, 90, 0x4208);
                int barH = 90 / SUB_COUNT;
                gfx->fillRect(DOOM_PANEL_W - 8, 20 + sel * barH, 4, barH, acc);

                gfx->setTextColor(0x9CD3); gfx->setCursor(8, 116);
                gfx->print("A:OPEN          B:BACK");
                redraw = false;
            }

            if (digitalRead(DOOM_PIN_BTN_UP) == LOW) {
                sel = (sel + SUB_COUNT - 1) % SUB_COUNT; toneBeep(600, 22); redraw = true; delay(150);
            } else if (digitalRead(DOOM_PIN_BTN_DOWN) == LOW) {
                sel = (sel + 1) % SUB_COUNT; toneBeep(500, 22); redraw = true; delay(150);
            } else if (digitalRead(DOOM_PIN_BTN_B) == LOW) {
                toneBeep(400, 30);
                while (digitalRead(DOOM_PIN_BTN_B) == LOW) delay(10);
                return;
            } else if (digitalRead(DOOM_PIN_BTN_A) == LOW || digitalRead(DOOM_PIN_BTN_START) == LOW) {
                toneBeep(880, 45);
                while (digitalRead(DOOM_PIN_BTN_A) == LOW || digitalRead(DOOM_PIN_BTN_START) == LOW) delay(10);
                if (sel == 0) {
                    if (DOOM_PIN_AUDIO >= 0) { ledcWrite(DOOM_PIN_AUDIO, 0); ledcDetach(DOOM_PIN_AUDIO); }
                    setCpuFrequencyMhz(perfModeRef() == 0 ? 240 : 80);
                    disp.runFpsBenchmark(true);
                    { Preferences sp; sp.begin("sys_cfg", true); if (sp.getUChar("spi_id", 1) == 0) Achievements::unlock(TR_OVERCLOCKER, &disp); sp.end(); }
                    setCpuFrequencyMhz(240);
                    if (DOOM_PIN_AUDIO >= 0) { ledcAttach(DOOM_PIN_AUDIO, 1000, 8); ledcWrite(DOOM_PIN_AUDIO, 0); }
                    redraw = true;
                } else if (sel == 1) {
                    if (DOOM_PIN_AUDIO >= 0) { ledcWrite(DOOM_PIN_AUDIO, 0); ledcDetach(DOOM_PIN_AUDIO); }
                    disp.runHardwareTest();
                    if (DOOM_PIN_AUDIO >= 0) { ledcAttach(DOOM_PIN_AUDIO, 1000, 8); ledcWrite(DOOM_PIN_AUDIO, 0); }
                    redraw = true;
                } else if (sel == 2) {
                    if (DOOM_PIN_AUDIO >= 0) { ledcWrite(DOOM_PIN_AUDIO, 0); ledcDetach(DOOM_PIN_AUDIO); }
                    setCpuFrequencyMhz(perfModeRef() == 0 ? 240 : 80);
                    disp.runFurmarkTest();
                    Achievements::updateTemp();
                    setCpuFrequencyMhz(240);
                    if (DOOM_PIN_AUDIO >= 0) { ledcAttach(DOOM_PIN_AUDIO, 1000, 8); ledcWrite(DOOM_PIN_AUDIO, 0); }
                    redraw = true;
                } else if (sel == 3) {
                    if (DOOM_PIN_AUDIO >= 0) { ledcWrite(DOOM_PIN_AUDIO, 0); ledcDetach(DOOM_PIN_AUDIO); }
                    disp.runSoundDemo(DOOM_PIN_AUDIO);
                    if (DOOM_PIN_AUDIO >= 0) { ledcAttach(DOOM_PIN_AUDIO, 1000, 8); ledcWrite(DOOM_PIN_AUDIO, 0); }
                    redraw = true;
                } else if (sel == 4) {
                    runPowerMonitor(disp);
                    redraw = true;
                    delay(100);
                } else {
                    return;
                }
            }
            delay(15);
        }
    }

private:
    static bool& soundStateRef() {
        static bool initialized = false;
        static bool enabled = true;
        if (!initialized) {
            Preferences p;
            p.begin("sys_cfg", true);
            enabled = p.getBool("snd", true);
            p.end();
            initialized = true;
        }
        return enabled;
    }

    static void toggleSoundEnabled() {
        bool& en = soundStateRef();
        en = !en;
        Preferences p;
        p.begin("sys_cfg", false);
        p.putBool("snd", en);
        p.end();
    }

    static void toneBeep(uint32_t freq, uint32_t ms) {
        if (DOOM_PIN_AUDIO < 0 || !soundStateRef()) return;
        ledcWriteTone(DOOM_PIN_AUDIO, freq); delay(ms); ledcWrite(DOOM_PIN_AUDIO, 0);
    }

    static int loadBest(const char* key) {
        Preferences p;
        p.begin("arcade", true);
        int val = p.getInt(key, 0);
        p.end();
        return val;
    }

    static void saveBest(const char* key, int val) {
        Preferences p;
        p.begin("arcade", false);
        p.putInt(key, val);
        p.end();
    }

    static bool checkExit(Display &disp) {
        disp.checkBatteryGuard();
        disp.drawMiniBatteryOnGfx(true);
        if (digitalRead(DOOM_PIN_BTN_START) == LOW && digitalRead(DOOM_PIN_BTN_SELECT) == LOW) {
            while (digitalRead(DOOM_PIN_BTN_START) == LOW || digitalRead(DOOM_PIN_BTN_SELECT) == LOW) delay(15);
            delay(180);
            return true;
        }
        return false;
    }

    static void fbFillRect(uint16_t* fb, int x, int y, int w, int h, uint16_t col) {
        if (x < 0) { w += x; x = 0; }
        if (y < 0) { h += y; y = 0; }
        if (x + w > DOOM_PANEL_W) w = DOOM_PANEL_W - x;
        if (y + h > DOOM_PANEL_H) h = DOOM_PANEL_H - y;
        if (w <= 0 || h <= 0) return;
        for (int yy = y; yy < y + h; yy++) {
            uint16_t* row = fb + yy * DOOM_PANEL_W + x;
            for (int xx = 0; xx < w; xx++) row[xx] = col;
        }
    }

    static void fbDrawCar(uint16_t* fb, int x, int y, uint16_t col) {
        fbFillRect(fb, x, y, 16, 22, col);
        fbFillRect(fb, x + 3, y + 4, 10, 5, 0x0000);
        fbFillRect(fb, x + 3, y + 14, 10, 4, 0x0000);
        fbFillRect(fb, x - 2, y + 3, 2, 5, 0x0000);
        fbFillRect(fb, x + 16, y + 3, 2, 5, 0x0000);
        fbFillRect(fb, x - 2, y + 14, 2, 5, 0x0000);
        fbFillRect(fb, x + 16, y + 14, 2, 5, 0x0000);
    }

    static void playRacer(Display &disp) {
        auto* gfx = disp.getCanvas();
        uint16_t* fb = disp.getBuffer();
        const int roadX = 28, roadW = 84;
        int playerLane = 1, score = 0, best = loadBest("racer"), stripeOffset = 0, lastScore = -1;
        struct Enemy { int lane; float y; uint16_t col; bool active; };
        Enemy enemies[3] = {{0, -30, 0xF800, true}, {2, -90, 0x001F, true}, {1, -150, 0xFFE0, false}};

        // Рисуем статичный текст панели ОДИН раз, чтобы не мигал!
        auto drawStaticUI = [&]() {
            gfx->fillRect(114, 0, 46, 128, 0x0000);
            gfx->setTextColor(0xFFFF); gfx->setTextSize(1);
            gfx->setCursor(117, 10); gfx->print("SCORE");
            gfx->setTextColor(0xFFE0);
            gfx->setCursor(117, 42); gfx->print("BEST");
            gfx->setTextColor(0xBDF7);
            gfx->setCursor(117, 82); gfx->print("A:GAS");
            gfx->setCursor(117, 104); gfx->print("SEL+ST");
            gfx->setCursor(117, 114); gfx->print("EXIT");
            lastScore = -1;
        };
        drawStaticUI();

        uint32_t lastMoveMs = 0;
        while (true) {
            if (checkExit(disp)) { if (best > loadBest("racer")) saveBest("racer", best);
                    if (best >= 50) Achievements::unlock(TR_RACER, &disp); while (checkExit(disp)) delay(10); return; }
            uint32_t now = millis();
            if (now - lastMoveMs > 120) {
                if (digitalRead(DOOM_PIN_BTN_LEFT) == LOW && playerLane > 0) { playerLane--; lastMoveMs = now; }
                else if (digitalRead(DOOM_PIN_BTN_RIGHT) == LOW && playerLane < 2) { playerLane++; lastMoveMs = now; }
            }

            bool turbo = (digitalRead(DOOM_PIN_BTN_A) == LOW || digitalRead(DOOM_PIN_BTN_UP) == LOW);
            float speed = (2.2f + score * 0.04f) * (turbo ? 1.7f : 1.0f);
            if (speed > 7.5f) speed = 7.5f;

            // Дорога рисуется в буфер (только левые 114 пикселей экрана!)
            fbFillRect(fb, 0, 0, 114, 128, 0x0320);
            fbFillRect(fb, roadX, 0, roadW, 128, 0x2104);
            fbFillRect(fb, roadX, 0, 1, 128, 0xFFFF);
            fbFillRect(fb, roadX + roadW - 1, 0, 1, 128, 0xFFFF);

            stripeOffset = (stripeOffset + (int)speed) % 24;
            for (int y = stripeOffset - 24; y < 128; y += 24) {
                fbFillRect(fb, roadX + 27, y, 2, 12, 0xFFFF);
                fbFillRect(fb, roadX + 55, y, 2, 12, 0xFFFF);
            }

            int px = roadX + playerLane * 28 + 6, py = 98;
            fbDrawCar(fb, px, py, 0x07E0);

            bool crashed = false;
            for (int i = 0; i < 2; i++) {
                if (!enemies[i].active) {
                    bool safeToSpawn = true;
                    for (int j = 0; j < 2; j++) {
                        if (enemies[j].active && enemies[j].y < 52.0f) safeToSpawn = false;
                    }
                    if (safeToSpawn && random(0, 100) < 6) {
                        enemies[i].active = true;
                        int otherLane = enemies[1 - i].active ? enemies[1 - i].lane : -1;
                        int newLane = random(0, 3);
                        if (newLane == otherLane && random(0, 100) < 70) newLane = (newLane + 1) % 3;
                        enemies[i].lane = newLane;
                        enemies[i].y = -24;
                        uint16_t cols[3] = {0xF800, 0x05FF, 0xF81F};
                        enemies[i].col = cols[random(0, 3)];
                    }
                    continue;
                }
                enemies[i].y += speed;
                int ex = roadX + enemies[i].lane * 28 + 6, ey = (int)enemies[i].y;
                fbDrawCar(fb, ex, ey, enemies[i].col);
                if (enemies[i].lane == playerLane && ey + 20 > py + 2 && ey < py + 20) crashed = true;
                if (ey > 128) {
                    enemies[i].active = false;
                    score += turbo ? 2 : 1;
                    if (score > best) best = score;
                    if (DOOM_PIN_AUDIO >= 0) ledcWriteTone(DOOM_PIN_AUDIO, 300 + (score % 10) * 30);
                }
            }

            // Упаковываем область дороги (114x128) и отправляем ОДНОЙ DMA-транзакцией SPI!
            uint16_t* pack = fb + 128 * DOOM_PANEL_W - 114 * 128;
            for (int y = 127; y >= 0; y--)
                memmove(pack + y * 114, fb + y * DOOM_PANEL_W, 114 * sizeof(uint16_t));
            gfx->draw16bitRGBBitmap(0, 0, pack, 114, 128);

            if (score != lastScore) {
                gfx->fillRect(117, 22, 40, 10, 0x0000);
                gfx->setTextColor(0x07E0); gfx->setCursor(117, 22); gfx->print(score);
                gfx->fillRect(117, 54, 40, 10, 0x0000);
                gfx->setTextColor(0xFFE0); gfx->setCursor(117, 54); gfx->print(best);
                lastScore = score;
            }

            if (crashed) {
                if (DOOM_PIN_AUDIO >= 0) ledcWrite(DOOM_PIN_AUDIO, 0);
                if (best > loadBest("racer")) saveBest("racer", best);
                    if (best >= 50) Achievements::unlock(TR_RACER, &disp);
                toneBeep(120, 350);
                gfx->fillRect(24, 46, 92, 34, 0x8800);
                gfx->drawRect(24, 46, 92, 34, 0xFFFF);
                gfx->setTextColor(0xFFFF);
                gfx->setCursor(42, 52); gfx->print("CRASHED!");
                gfx->setCursor(32, 66); gfx->print("A: Restart");
                while (true) {
                    if (checkExit(disp)) return;
                    if (digitalRead(DOOM_PIN_BTN_A) == LOW) {
                        delay(200); score = 0; playerLane = 1;
                        for (int k = 0; k < 3; k++) enemies[k].active = false;
                        drawStaticUI();
                        break;
                    }
                    delay(20);
                }
            }
            delay(20);
            if (DOOM_PIN_AUDIO >= 0) ledcWrite(DOOM_PIN_AUDIO, 0);
        }
    }
    static void playTetris(Display &disp) {
        auto* gfx = disp.getCanvas();
        uint16_t* fb = disp.getBuffer();
        const int W = 10, H = 20, SZ = 6, ox = 20, oy = 4;
        uint8_t grid[H][W] = {0};
        const uint16_t colors[8] = {0x0000, 0x07FF, 0xFFE0, 0xF81F, 0x07E0, 0xF800, 0x001F, 0xFD20};
        const uint16_t shapes[7][4] = {
            {0x0F00, 0x2222, 0x00F0, 0x4444}, {0x6600, 0x6600, 0x6600, 0x6600},
            {0x0E40, 0x4C40, 0x4E00, 0x4640}, {0x06C0, 0x8C40, 0x06C0, 0x8C40},
            {0x0C60, 0x4C80, 0x0C60, 0x4C80}, {0x0E20, 0x44C0, 0x8E00, 0x6440},
            {0x0E80, 0xC440, 0x2E00, 0x4460}
        };

        int curType = random(0, 7), curRot = 0, curX = 3, curY = 0, score = 0, best = loadBest("tetris"), lastScore = -1;
        uint32_t lastFall = millis(), lastInput = 0;
        bool prevRot = false;

        auto collides = [&](int nx, int ny, int nrot) {
            uint16_t mask = shapes[curType][nrot];
            for (int r = 0; r < 4; r++)
                for (int c = 0; c < 4; c++)
                    if (mask & (0x8000 >> (r * 4 + c))) {
                        int gx = nx + c, gy = ny + r;
                        if (gx < 0 || gx >= W || gy >= H) return true;
                        if (gy >= 0 && grid[gy][gx]) return true;
                    }
            return false;
        };

        gfx->fillScreen(0x0000);
        gfx->drawRect(ox - 1, oy - 1, W * SZ + 2, H * SZ + 2, 0xFFFF);
        gfx->setTextColor(0xFFFF); gfx->setTextSize(1);
        gfx->setCursor(94, 14); gfx->print("TETRIS");
        gfx->setTextColor(0x07E0); gfx->setCursor(94, 30); gfx->print("SCORE:");
        gfx->setTextColor(0xFFE0); gfx->setCursor(94, 52); gfx->printf("BEST:%d", best);
        gfx->setTextColor(0xBDF7); gfx->setCursor(94, 72); gfx->print("A:ROTATE");
        gfx->setCursor(94, 96); gfx->print("SEL+ST:EX");

        while (true) {
            if (checkExit(disp)) { if (score > best) best = score; if (best > loadBest("tetris")) saveBest("tetris", best); while (checkExit(disp)) delay(10); return; }
            uint32_t now = millis();
            if (now - lastInput > 110) {
                if (digitalRead(DOOM_PIN_BTN_LEFT) == LOW && !collides(curX - 1, curY, curRot)) { curX--; lastInput = now; }
                else if (digitalRead(DOOM_PIN_BTN_RIGHT) == LOW && !collides(curX + 1, curY, curRot)) { curX++; lastInput = now; }
            }
            bool rotDown = (digitalRead(DOOM_PIN_BTN_A) == LOW || digitalRead(DOOM_PIN_BTN_UP) == LOW);
            if (rotDown && !prevRot) {
                int nr = (curRot + 1) % 4;
                if (!collides(curX, curY, nr)) { curRot = nr; toneBeep(700, 15); }
            }
            prevRot = rotDown;

            uint32_t step = (digitalRead(DOOM_PIN_BTN_DOWN) == LOW) ? 50 : 380;
            if (now - lastFall > step) {
                lastFall = now;
                if (!collides(curX, curY + 1, curRot)) curY++;
                else {
                    uint16_t mask = shapes[curType][curRot];
                    for (int r = 0; r < 4; r++)
                        for (int c = 0; c < 4; c++)
                            if ((mask & (0x8000 >> (r * 4 + c))) && curY + r >= 0) grid[curY + r][curX + c] = curType + 1;

                    for (int r = H - 1; r >= 0; r--) {
                        bool full = true;
                        for (int c = 0; c < W; c++) if (!grid[r][c]) full = false;
                        if (full) {
                            score += 100; toneBeep(950, 40);
                            for (int rr = r; rr > 0; rr--) memcpy(grid[rr], grid[rr - 1], W);
                            memset(grid[0], 0, W); r++;
                        }
                    }
                    curType = random(0, 7); curRot = 0; curX = 3; curY = 0;
                    if (collides(curX, curY, curRot)) { if (score > best) { best = score; saveBest("tetris", best); }
                    if (best >= 2000) Achievements::unlock(TR_TETRIS, &disp); toneBeep(150, 300); memset(grid, 0, sizeof(grid)); score = 0; lastScore = -1; }
                }
            }

            // Рисуем только стакан 60x120 в буфер
            fbFillRect(fb, 0, 0, W * SZ, H * SZ, 0x0000);
            for (int r = 0; r < H; r++)
                for (int c = 0; c < W; c++)
                    if (grid[r][c]) fbFillRect(fb, c * SZ, r * SZ, SZ - 1, SZ - 1, colors[grid[r][c]]);

            uint16_t mask = shapes[curType][curRot];
            for (int r = 0; r < 4; r++)
                for (int c = 0; c < 4; c++)
                    if ((mask & (0x8000 >> (r * 4 + c))) && curY + r >= 0)
                        fbFillRect(fb, (curX + c) * SZ, (curY + r) * SZ, SZ - 1, SZ - 1, colors[curType + 1]);

            uint16_t* pack = fb + 120 * DOOM_PANEL_W - 60 * 120;
            for (int y = H * SZ - 1; y >= 0; y--)
                memmove(pack + y * (W * SZ), fb + y * DOOM_PANEL_W, (W * SZ) * sizeof(uint16_t));
            gfx->draw16bitRGBBitmap(ox, oy, pack, W * SZ, H * SZ);

            if (score != lastScore) {
                gfx->fillRect(94, 40, 62, 24, 0x0000);
                gfx->setTextColor(0x07E0); gfx->setCursor(94, 40); gfx->print(score);
                if (score > best) best = score;
                gfx->setTextColor(0xFFE0); gfx->setCursor(94, 52); gfx->printf("BEST:%d", best);
                lastScore = score;
            }
            delay(20);
        }
    }
    static void playSnake(Display &disp) {
        auto* gfx = disp.getCanvas();
        uint16_t* fb = disp.getBuffer();
        const int GW = 26, GH = 18, SZ = 6, ox = 2, oy = 16;
        int sx[120], sy[120], len = 4, dx = 1, dy = 0, score = 0, best = loadBest("snake"), lastScore = -1;
        for (int i = 0; i < len; i++) { sx[i] = 10 - i; sy[i] = 9; }
        int fx = random(1, GW - 1), fy = random(1, GH - 1);

        gfx->fillScreen(0x0000);
        gfx->drawRect(ox - 1, oy - 1, GW * SZ + 2, GH * SZ + 2, 0xFFFF);
        gfx->setTextColor(0xFFFF); gfx->setTextSize(1);
        gfx->setCursor(4, 4); gfx->print("SC:");
        gfx->setTextColor(0xFFE0); gfx->setCursor(54, 4); gfx->printf("HI:%d", best);
        gfx->setTextColor(0xBDF7); gfx->setCursor(110, 4); gfx->print("SEL+ST");

        while (true) {
            if (checkExit(disp)) { if (score > best) best = score; if (best > loadBest("snake")) saveBest("snake", best); while (checkExit(disp)) delay(10); return; }
            if (digitalRead(DOOM_PIN_BTN_UP) == LOW && dy == 0) { dx = 0; dy = -1; }
            else if (digitalRead(DOOM_PIN_BTN_DOWN) == LOW && dy == 0) { dx = 0; dy = 1; }
            else if (digitalRead(DOOM_PIN_BTN_LEFT) == LOW && dx == 0) { dx = -1; dy = 0; }
            else if (digitalRead(DOOM_PIN_BTN_RIGHT) == LOW && dx == 0) { dx = 1; dy = 0; }

            int nx = (sx[0] + dx + GW) % GW, ny = (sy[0] + dy + GH) % GH;
            bool hit = false;
            for (int i = 0; i < len; i++) if (sx[i] == nx && sy[i] == ny) hit = true;
            if (hit) {
                if (score > best) { best = score; saveBest("snake", best); }
                toneBeep(140, 300); len = 4; dx = 1; dy = 0; score = 0; lastScore = -1;
                for (int i = 0; i < len; i++) { sx[i] = 10 - i; sy[i] = 9; }
                continue;
            }

            for (int i = len; i > 0; i--) { sx[i] = sx[i - 1]; sy[i] = sy[i - 1]; }
            sx[0] = nx; sy[0] = ny;

            if (nx == fx && ny == fy) {
                if (len < 115) len++;
                score += 10; toneBeep(850, 30);
                fx = random(0, GW); fy = random(0, GH);
            }

            // Рисуем только игровое поле 156x108 в буфер
            fbFillRect(fb, 0, 0, GW * SZ, GH * SZ, 0x0000);
            fbFillRect(fb, fx * SZ, fy * SZ, SZ - 1, SZ - 1, 0xF800);
            for (int i = 0; i < len; i++)
                fbFillRect(fb, sx[i] * SZ, sy[i] * SZ, SZ - 1, SZ - 1, i == 0 ? 0xFFE0 : 0x07E0);

            uint16_t* pack = fb + 128 * DOOM_PANEL_W - 156 * 108;
            for (int y = GH * SZ - 1; y >= 0; y--)
                memmove(pack + y * (GW * SZ), fb + y * DOOM_PANEL_W, (GW * SZ) * sizeof(uint16_t));
            gfx->draw16bitRGBBitmap(ox, oy, pack, GW * SZ, GH * SZ);

            if (score != lastScore) {
                gfx->fillRect(22, 4, 90, 10, 0x0000);
                gfx->setTextColor(0x07E0); gfx->setCursor(22, 4); gfx->print(score);
                if (score > best) best = score;
                gfx->setTextColor(0xFFE0); gfx->setCursor(54, 4); gfx->printf("HI:%d", best);
                lastScore = score;
            }
            delay(100);
        }
    }

    static void playArkanoid(Display &disp) {
        auto* gfx = disp.getCanvas();
        uint16_t* fb = disp.getBuffer();
        const int ROWS = 5, COLS = 8, BW = 18, BH = 6, ox = 8, oy = 18;
        const uint16_t rowCols[ROWS] = {0xF800, 0xFD20, 0xFFE0, 0x07E0, 0x05FF};
        bool bricks[ROWS][COLS];

        auto resetBricks = [&]() {
            for (int r = 0; r < ROWS; r++)
                for (int c = 0; c < COLS; c++)
                    bricks[r][c] = true;
        };
        resetBricks();

        int padX = 64, padW = 30, padY = 118;
        float bx = 79.0f, by = 113.0f, vx = 1.6f, vy = -1.8f;
        bool stuck = true;
        int score = 0, best = loadBest("arkanoid"), lastScore = -1;

        gfx->fillScreen(0x0000);
        gfx->setTextColor(0xFFFF); gfx->setTextSize(1);
        gfx->setCursor(4, 3); gfx->print("SC:");
        gfx->setTextColor(0xFFE0); gfx->setCursor(54, 3); gfx->printf("HI:%d", best);
        gfx->setTextColor(0xBDF7); gfx->setCursor(108, 3); gfx->print("SEL+ST");
        disp.drawMiniBatteryOnGfx(true);

        while (true) {
            if (checkExit(disp)) { if (score > best) best = score; if (best > loadBest("arkanoid")) saveBest("arkanoid", best); while (checkExit(disp)) delay(10); return; }

            if (digitalRead(DOOM_PIN_BTN_LEFT) == LOW && padX > 2) padX -= 3;
            if (digitalRead(DOOM_PIN_BTN_RIGHT) == LOW && padX < DOOM_PANEL_W - padW - 2) padX += 3;

            if (stuck) {
                bx = padX + padW / 2.0f;
                by = padY - 4.0f;
                if (digitalRead(DOOM_PIN_BTN_A) == LOW) {
                    stuck = false;
                    vx = (random(0, 2) == 0) ? -1.6f : 1.6f;
                    vy = -1.9f;
                    toneBeep(650, 25);
                }
            } else {
                bx += vx;
                by += vy;

                if (bx <= 2.0f) { bx = 2.0f; vx = -vx; toneBeep(420, 10); }
                if (bx >= DOOM_PANEL_W - 5.0f) { bx = DOOM_PANEL_W - 5.0f; vx = -vx; toneBeep(420, 10); }
                if (by <= 14.0f) { by = 14.0f; vy = -vy; toneBeep(480, 10); }

                // Отскок от ракетки с изменением угла по месту удара
                if (vy > 0 && by + 3 >= padY && by <= padY + 4 && bx + 3 >= padX && bx <= padX + padW) {
                    float hitPos = ((bx + 1.5f) - (padX + padW / 2.0f)) / (padW / 2.0f);
                    vx = hitPos * 2.4f;
                    if (fabsf(vx) < 0.5f) vx = (vx < 0) ? -0.6f : 0.6f;
                    vy = -fabsf(vy);
                    by = padY - 4.0f;
                    toneBeep(550, 15);
                }

                // Столкновение с кирпичами
                int remain = 0;
                for (int r = 0; r < ROWS; r++) {
                    for (int c = 0; c < COLS; c++) {
                        if (!bricks[r][c]) continue;
                        remain++;
                        int rx = ox + c * BW, ry = oy + r * BH;
                        if (bx + 3 >= rx && bx <= rx + BW - 2 && by + 3 >= ry && by <= ry + BH - 2) {
                            bricks[r][c] = false;
                            remain--;
                            vy = -vy;
                            score += (ROWS - r) * 10;
                            if (score > best) best = score;
                            toneBeep(750 + (ROWS - r) * 60, 15);
                            break;
                        }
                    }
                }
                if (remain == 0) {
                    resetBricks();
                    stuck = true;
                    vy *= 1.08f;
                    toneBeep(1000, 80);
                }

                // Падение шарика вниз
                if (by > DOOM_PANEL_H) {
                    if (best > loadBest("arkanoid")) saveBest("arkanoid", best);
                    toneBeep(140, 280);
                    score = 0;
                    lastScore = -1;
                    stuck = true;
                    resetBricks();
                }
            }

            // Отрисовка игрового поля (y = 13..127) в буфер SRAM
            fbFillRect(fb, 0, 0, DOOM_PANEL_W, 115, 0x0000);
            for (int r = 0; r < ROWS; r++)
                for (int c = 0; c < COLS; c++)
                    if (bricks[r][c])
                        fbFillRect(fb, ox + c * BW, oy - 13 + r * BH, BW - 2, BH - 2, rowCols[r]);

            fbFillRect(fb, padX, padY - 13, padW, 4, 0xFFFF);
            fbFillRect(fb, (int)bx, (int)by - 13, 3, 3, 0xFFE0);

            gfx->draw16bitRGBBitmap(0, 13, fb, DOOM_PANEL_W, 115);

            if (score != lastScore) {
                gfx->fillRect(22, 3, 84, 9, 0x0000);
                gfx->setTextColor(0x07E0); gfx->setCursor(22, 3); gfx->print(score);
                gfx->setTextColor(0xFFE0); gfx->setCursor(54, 3); gfx->printf("HI:%d", best);
                lastScore = score;
            }
            delay(18);
        }
    }

    static void playMinesweeper(Display &disp) {
        auto* gfx = disp.getCanvas();
        const int COLS = 10, ROWS = 8, MINES = 12;
        const int CW = 15, CH = 13, OX = 5, OY = 18;
        const uint16_t numCols[9] = {0x7BEF, 0x05FF, 0x07E0, 0xF800, 0x001F, 0x8800, 0x07FF, 0xFFFF, 0xBDF7};

        uint8_t board[ROWS][COLS];
        uint8_t state[ROWS][COLS];
        int cx = 4, cy = 3, flagsLeft = MINES;
        bool generated = false, gameOver = false, win = false;
        uint32_t startMs = 0, elapsedSec = 0;
        int bestSec = loadBest("mines");

        auto resetGame = [&]() {
            memset(board, 0, sizeof(board));
            memset(state, 0, sizeof(state));
            flagsLeft = MINES; generated = false; gameOver = false; win = false;
            startMs = 0; elapsedSec = 0;
        };

        auto placeMines = [&](int safeX, int safeY) {
            int placed = 0;
            while (placed < MINES) {
                int rx = random(0, COLS), ry = random(0, ROWS);
                if (board[ry][rx] == 9) continue;
                if (abs(rx - safeX) <= 1 && abs(ry - safeY) <= 1) continue;
                board[ry][rx] = 9;
                placed++;
            }
            for (int r = 0; r < ROWS; r++) {
                for (int c = 0; c < COLS; c++) {
                    if (board[r][c] == 9) continue;
                    uint8_t cnt = 0;
                    for (int dr = -1; dr <= 1; dr++)
                        for (int dc = -1; dc <= 1; dc++) {
                            int nr = r + dr, nc = c + dc;
                            if (nr >= 0 && nr < ROWS && nc >= 0 && nc < COLS && board[nr][nc] == 9) cnt++;
                        }
                    board[r][c] = cnt;
                }
            }
            generated = true;
            startMs = millis();
        };

        auto revealCell = [&](auto& self, int x, int y) -> void {
            if (x < 0 || x >= COLS || y < 0 || y >= ROWS || state[y][x] != 0) return;
            state[y][x] = 1;
            if (board[y][x] == 0) {
                for (int dr = -1; dr <= 1; dr++)
                    for (int dc = -1; dc <= 1; dc++)
                        if (dr != 0 || dc != 0) self(self, x + dc, y + dr);
            }
        };

        resetGame();
        bool redraw = true;

        while (true) {
            if (checkExit(disp)) { while (checkExit(disp)) delay(10); return; }

            if (generated && !gameOver && !win) {
                uint32_t sec = (millis() - startMs) / 1000;
                if (sec != elapsedSec) { elapsedSec = sec; redraw = true; }
            }

            if (redraw) {
                gfx->fillScreen(0x0000);
                gfx->fillRect(0, 0, DOOM_PANEL_W, 14, 0x10A2);
                gfx->setTextSize(1);
                gfx->setTextColor(0xF800); gfx->setCursor(4, 3); gfx->printf("M:%d", flagsLeft);
                gfx->setTextColor(0xFFFF); gfx->setCursor(44, 3); gfx->printf("T:%lus", (unsigned long)elapsedSec);
                if (bestSec > 0) {
                    gfx->setTextColor(0xFFE0); gfx->setCursor(86, 3); gfx->printf("HI:%ds", bestSec);
                }
                disp.drawMiniBatteryOnGfx(true);

                for (int r = 0; r < ROWS; r++) {
                    for (int c = 0; c < COLS; c++) {
                        int px = OX + c * CW, py = OY + r * CH;
                        if (state[r][c] == 0) {
                            gfx->fillRect(px + 1, py + 1, CW - 2, CH - 2, 0x5AEB);
                        } else if (state[r][c] == 2) {
                            gfx->fillRect(px + 1, py + 1, CW - 2, CH - 2, 0x5AEB);
                            gfx->setTextColor(0xF800); gfx->setCursor(px + 5, py + 3); gfx->print("F");
                        } else {
                            gfx->fillRect(px + 1, py + 1, CW - 2, CH - 2, 0x18E3);
                            if (board[r][c] == 9) gfx->fillCircle(px + CW / 2, py + CH / 2, 3, 0xF800);
                            else if (board[r][c] > 0) {
                                gfx->setTextColor(numCols[board[r][c]]);
                                gfx->setCursor(px + 5, py + 3);
                                gfx->print(board[r][c]);
                            }
                        }
                        if (c == cx && r == cy) gfx->drawRect(px, py, CW, CH, 0xFFE0);
                    }
                }

                if (gameOver || win) {
                    gfx->fillRoundRect(20, 48, 120, 36, 5, win ? 0x0320 : 0x8800);
                    gfx->drawRoundRect(20, 48, 120, 36, 5, 0xFFFF);
                    gfx->setTextColor(0xFFFF);
                    gfx->setCursor(win ? 48 : 42, 54);
                    gfx->print(win ? "CLEARED!" : "BOOM! OVER");
                    gfx->setCursor(32, 68);
                    gfx->print("A: Play Again");
                }
                redraw = false;
            }

            if (digitalRead(DOOM_PIN_BTN_UP) == LOW) { cy = (cy + ROWS - 1) % ROWS; redraw = true; delay(130); }
            else if (digitalRead(DOOM_PIN_BTN_DOWN) == LOW) { cy = (cy + 1) % ROWS; redraw = true; delay(130); }
            else if (digitalRead(DOOM_PIN_BTN_LEFT) == LOW) { cx = (cx + COLS - 1) % COLS; redraw = true; delay(130); }
            else if (digitalRead(DOOM_PIN_BTN_RIGHT) == LOW) { cx = (cx + 1) % COLS; redraw = true; delay(130); }
            else if (digitalRead(DOOM_PIN_BTN_B) == LOW && !gameOver && !win) {
                while (digitalRead(DOOM_PIN_BTN_B) == LOW) delay(10);
                if (state[cy][cx] == 0 && flagsLeft > 0) { state[cy][cx] = 2; flagsLeft--; toneBeep(700, 15); redraw = true; }
                else if (state[cy][cx] == 2) { state[cy][cx] = 0; flagsLeft++; toneBeep(500, 15); redraw = true; }
            }
            else if (digitalRead(DOOM_PIN_BTN_A) == LOW) {
                while (digitalRead(DOOM_PIN_BTN_A) == LOW) delay(10);
                if (gameOver || win) { resetGame(); redraw = true; }
                else if (state[cy][cx] == 0) {
                    if (!generated) placeMines(cx, cy);
                    if (board[cy][cx] == 9) {
                        gameOver = true;
                        for (int r = 0; r < ROWS; r++)
                            for (int c = 0; c < COLS; c++)
                                if (board[r][c] == 9) state[r][c] = 1;
                        toneBeep(130, 320);
                    } else {
                        revealCell(revealCell, cx, cy);
                        toneBeep(650, 20);
                        int closedSafe = 0;
                        for (int r = 0; r < ROWS; r++)
                            for (int c = 0; c < COLS; c++)
                                if (board[r][c] != 9 && state[r][c] != 1) closedSafe++;
                        if (closedSafe == 0) {
                            win = true;
                            int finalSec = (int)((millis() - startMs) / 1000);
                            if (finalSec < 1) finalSec = 1;
                            if (bestSec == 0 || finalSec < bestSec) { bestSec = finalSec; saveBest("mines", bestSec); }
                            if (finalSec <= 45) Achievements::unlock(TR_SAPPER, &disp);
                            toneBeep(1040, 120);
                        }
                    }
                    redraw = true;
                }
            }
            delay(15);
        }
    }
};
