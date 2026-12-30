#pragma once
#include <Arduino.h>
#include <Preferences.h>
#include "Display.h"
#include "hw_conf.h"

enum TrophyId : uint8_t {
    TR_FIRST_BLOOD = 0, TR_DOOMSLAYER = 1, TR_TETRIS = 2, TR_RACER = 3,
    TR_SAPPER = 4, TR_OVERCLOCKER = 5, TR_STRESS = 6, TR_HACKER = 7, TR_COUNT = 8
};

class Achievements {
public:
    static void onBoot() {
        Preferences p; p.begin("stats", false);
        p.putUInt("boots", p.getUInt("boots", 0) + 1);
        float maxT = p.getFloat("max_t", 0.0f), curT = temperatureRead();
        if (curT > maxT && curT < 110.0f) p.putFloat("max_t", curT);
        p.end();
    }

    static void recordPlaySeconds(uint32_t sec, bool isDoom = false) {
        if (sec == 0) return;
        Preferences p; p.begin("stats", false);
        p.putUInt("play_sec", p.getUInt("play_sec", 0) + sec);
        if (isDoom) {
            uint32_t dSec = p.getUInt("doom_sec", 0) + sec;
            p.putUInt("doom_sec", dSec); p.end();
            unlock(TR_FIRST_BLOOD);
            if (dSec >= 1800) unlock(TR_DOOMSLAYER);
        } else p.end();
        updateTemp();
    }

    static void updateTemp(float t = -1.0f) {
        if (t < 0.0f) t = temperatureRead();
        if (t <= 0.0f || t > 110.0f) return;
        Preferences p; p.begin("stats", false);
        if (t > p.getFloat("max_t", 0.0f)) p.putFloat("max_t", t);
        p.end();
        if (t >= 55.0f) unlock(TR_STRESS);
    }

    static int unlockedCount() {
        Preferences p; p.begin("stats", true);
        uint16_t mask = p.getUShort("tr_mask", 0); p.end();
        int c = 0; for (int i = 0; i < TR_COUNT; i++) if (mask & (1 << i)) c++;
        return c;
    }

    static void unlock(uint8_t id, Display* disp = nullptr) {
        if (id >= TR_COUNT) return;
        Preferences p; p.begin("stats", false);
        uint16_t mask = p.getUShort("tr_mask", 0);
        if (mask & (1 << id)) { p.end(); return; }
        p.putUShort("tr_mask", mask | (1 << id)); p.end();
        if (disp) showUnlockBanner(*disp, id);
    }

    static void showUnlockBanner(Display &disp, uint8_t id) {
        static const char* names[TR_COUNT] = {
            "FIRST BLOOD", "DOOMSLAYER", "TETRIS MASTER", "ROAD WARRIOR",
            "SAPPER PRO", "OVERCLOCKER", "STRESS TESTER", "SECRET HACKER"
        };
        auto* gfx = disp.getCanvas(); if (!gfx) return;
        gfx->fillRoundRect(12, 4, DOOM_PANEL_W - 24, 24, 5, 0x0320);
        gfx->drawRoundRect(12, 4, DOOM_PANEL_W - 24, 24, 5, 0xFFE0);
        gfx->setTextSize(1); gfx->setTextColor(0xFFE0); gfx->setCursor(22, 8); gfx->print("TROPHY UNLOCKED!");
        gfx->setTextColor(0xFFFF); gfx->setCursor(22, 18); gfx->print(names[id % TR_COUNT]);
        if (DOOM_PIN_AUDIO >= 0) {
            ledcWriteTone(DOOM_PIN_AUDIO, 880); delay(60);
            ledcWriteTone(DOOM_PIN_AUDIO, 1175); delay(90);
            ledcWrite(DOOM_PIN_AUDIO, 0);
        }
        delay(950);
    }

    static void showTrophiesScreen(Display &disp, uint16_t acc, uint16_t hdrBg) {
        static const char* names[TR_COUNT] = {
            "FIRST BLOOD", "DOOMSLAYER", "TETRIS MASTER", "ROAD WARRIOR",
            "SAPPER PRO", "OVERCLOCKER", "STRESS TESTER", "SECRET HACKER"
        };
        static const char* descs[TR_COUNT] = {
            "Launch DOOM 3D once", "Play DOOM for 30+ min",
            "Score 2000+ in Tetris", "Score 50+ in Racer",
            "Clear Mines under 45s", "Run Bench @ 80MHz SPI",
            "Reach 55C+ in Furmark", "Find secret TV-B-Gone"
        };
        auto* gfx = disp.getCanvas();
        Preferences p; p.begin("stats", true);
        uint32_t boots = p.getUInt("boots", 1), playSec = p.getUInt("play_sec", 0), doomSec = p.getUInt("doom_sec", 0);
        float maxT = p.getFloat("max_t", temperatureRead()); uint16_t mask = p.getUShort("tr_mask", 0);
        p.end();

        int unlocked = unlockedCount();
        const char* rank = (unlocked >= 7) ? "LEGEND" : ((unlocked >= 4) ? "VETERAN" : ((unlocked >= 2) ? "MARINE" : "ROOKIE"));
        int sel = 0, topIdx = 0; bool redraw = true;

        while (true) {
            disp.checkBatteryGuard();
            if (redraw) {
                gfx->fillScreen(0x0000); gfx->fillRect(0, 0, DOOM_PANEL_W, 16, hdrBg);
                gfx->drawFastHLine(0, 16, DOOM_PANEL_W, acc);
                gfx->setTextColor(acc); gfx->setTextSize(1); gfx->setCursor(6, 4);
                gfx->printf("PROFILE (%d/%d)", unlocked, TR_COUNT);
                disp.drawMiniBatteryOnGfx(true);

                gfx->drawRoundRect(5, 19, DOOM_PANEL_W - 10, 29, 4, 0x2104);
                gfx->setTextColor(0xFFE0); gfx->setCursor(9, 22); gfx->printf("RANK:%s  BOOT:%lu", rank, (unsigned long)boots);
                gfx->setTextColor(0x9CD3); gfx->setCursor(9, 32); gfx->printf("TIME:%lum (DOOM:%lum)", (unsigned long)(playSec / 60), (unsigned long)(doomSec / 60));
                gfx->setCursor(9, 40); gfx->printf("MAX TEMP: %.1f C", maxT);

                if (sel < topIdx) topIdx = sel;
                if (sel >= topIdx + 3) topIdx = sel - 2;
                for (int i = 0; i < 3; i++) {
                    int idx = topIdx + i, y = 51 + i * 17; bool ok = (mask & (1 << idx)) != 0;
                    if (idx == sel) { gfx->fillRoundRect(5, y, DOOM_PANEL_W - 15, 15, 3, acc); gfx->setTextColor(0x0000); }
                    else { gfx->drawRoundRect(5, y, DOOM_PANEL_W - 15, 15, 3, ok ? 0x07E0 : 0x2104); gfx->setTextColor(ok ? 0x07E0 : 0x7BEF); }
                    gfx->setCursor(9, y + 4); gfx->print(ok ? "[+] " : "[ ] "); gfx->print(names[idx]);
                }
                gfx->drawRect(DOOM_PANEL_W - 7, 51, 3, 49, 0x4208);
                int barH = (49 * 3) / TR_COUNT, barY = 51 + (sel * (49 - barH)) / (TR_COUNT - 1);
                gfx->fillRect(DOOM_PANEL_W - 7, barY, 3, barH, acc);

                gfx->fillRect(0, 104, DOOM_PANEL_W, 24, 0x0841); gfx->drawFastHLine(0, 104, DOOM_PANEL_W, 0x2104);
                gfx->setTextColor(0xFFFF); gfx->setCursor(6, 107); gfx->print(descs[sel]);
                gfx->setTextColor(0x9CD3); gfx->setCursor(6, 117); gfx->print("U/D:SCROLL      B:BACK");
                redraw = false;
            }
            if (digitalRead(DOOM_PIN_BTN_UP) == LOW) { sel = (sel + TR_COUNT - 1) % TR_COUNT; redraw = true; delay(140); }
            else if (digitalRead(DOOM_PIN_BTN_DOWN) == LOW) { sel = (sel + 1) % TR_COUNT; redraw = true; delay(140); }
            else if (digitalRead(DOOM_PIN_BTN_B) == LOW) { while (digitalRead(DOOM_PIN_BTN_B) == LOW) delay(10); delay(100); return; }
            delay(15);
        }
    }
};
