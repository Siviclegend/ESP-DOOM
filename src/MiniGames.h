#pragma once
#include <Arduino.h>
#include <Preferences.h>
#include "Display.h"
#include "hw_conf.h"

class MiniGames {
public:
    static int showLauncher(Display &disp) {
        auto* gfx = disp.getCanvas();
        const char* items[] = {"1. DOOM (3D FPS)", "2. STREET RACER", "3. TETRIS", "4. SNAKE", "5. ARKANOID", "6. BENCHMARK"};
        int sel = 0;
        bool redraw = true;

        while (true) {
            disp.checkBatteryGuard();
            if (redraw) {
                gfx->fillScreen(0x0000);
                gfx->fillRect(0, 0, DOOM_PANEL_W, 18, 0x8800);
                gfx->setTextColor(0xFFFF); gfx->setTextSize(1);
                gfx->setCursor(16, 5); gfx->print("POCKET CONSOLE");

                float vBat = (analogReadMilliVolts(DOOM_PIN_BAT_ADC) * 2.039f) / 1000.0f;
                int pct = (int)((vBat - 3.40f) * 100.0f / (4.18f - 3.40f));
                if (pct < 0) pct = 0; if (pct > 100) pct = 100;

                for (int i = 0; i < 6; i++) {
                    int y = 21 + i * 14;
                    if (i == sel) {
                        gfx->fillRect(8, y - 3, DOOM_PANEL_W - 16, 14, 0x07E0);
                        gfx->setTextColor(0x0000);
                    } else gfx->setTextColor(0xFFFF);
                    gfx->setCursor(14, y); gfx->print(items[i]);
                }

                gfx->drawFastHLine(0, 106, DOOM_PANEL_W, 0x4208);
                gfx->setTextColor(0xFFE0); gfx->setCursor(8, 112);
                if (vBat > 1.5f) gfx->printf("BAT:%d%%  A:Play", pct);
                else gfx->print("USB PWR  A:Play");
                redraw = false;
            }

            if (digitalRead(DOOM_PIN_BTN_UP) == LOW) {
                sel = (sel + 5) % 6; toneBeep(600, 25); redraw = true; delay(160);
            } else if (digitalRead(DOOM_PIN_BTN_DOWN) == LOW) {
                sel = (sel + 1) % 6; toneBeep(500, 25); redraw = true; delay(160);
            } else if (digitalRead(DOOM_PIN_BTN_A) == LOW || digitalRead(DOOM_PIN_BTN_START) == LOW) {
                toneBeep(880, 50);
                while (digitalRead(DOOM_PIN_BTN_A) == LOW || digitalRead(DOOM_PIN_BTN_START) == LOW) delay(10);
                gfx->fillScreen(0x0000);
                return sel;
            }
            delay(15);
        }
    }

    static void runArcadeLoop(Display &disp) {
        setCpuFrequencyMhz(80);
        if (DOOM_PIN_AUDIO >= 0) { ledcAttach(DOOM_PIN_AUDIO, 1000, 8); ledcWrite(DOOM_PIN_AUDIO, 0); }
        while (true) {
            int choice = showLauncher(disp);
            if (choice == 0) {
                if (DOOM_PIN_AUDIO >= 0) { ledcWrite(DOOM_PIN_AUDIO, 0); ledcDetach(DOOM_PIN_AUDIO); }
                setCpuFrequencyMhz(240);
                return;
            }
            else if (choice == 1) playRacer(disp);
            else if (choice == 2) playTetris(disp);
            else if (choice == 3) playSnake(disp);
            else if (choice == 4) playArkanoid(disp);
            else if (choice == 5) showBenchmarkMenu(disp);
        }
    }

    static void showBenchmarkMenu(Display &disp) {
        auto* gfx = disp.getCanvas();
        const char* subItems[] = {"1. HW BENCHMARK", "2. PAD & AUDIO", "3. FURMARK 3D", "4. SOUND DEMO", "5. <- BACK"};
        int sel = 0;
        bool redraw = true;

        while (true) {
            disp.checkBatteryGuard();
            if (redraw) {
                gfx->fillScreen(0x0000);
                gfx->fillRect(0, 0, DOOM_PANEL_W, 18, 0x001F);
                gfx->setTextColor(0xFFFF); gfx->setTextSize(1);
                gfx->setCursor(28, 5); gfx->print("BENCHMARK");

                for (int i = 0; i < 5; i++) {
                    int y = 22 + i * 16;
                    if (i == sel) {
                        gfx->fillRect(8, y - 3, DOOM_PANEL_W - 16, 15, 0x07E0);
                        gfx->setTextColor(0x0000);
                    } else gfx->setTextColor(0xFFFF);
                    gfx->setCursor(14, y); gfx->print(subItems[i]);
                }

                gfx->drawFastHLine(0, 106, DOOM_PANEL_W, 0x4208);
                gfx->setTextColor(0xBDF7); gfx->setCursor(8, 112);
                gfx->print("A:Select   B:Back");
                redraw = false;
            }

            if (digitalRead(DOOM_PIN_BTN_UP) == LOW) {
                sel = (sel + 4) % 5; toneBeep(600, 25); redraw = true; delay(160);
            } else if (digitalRead(DOOM_PIN_BTN_DOWN) == LOW) {
                sel = (sel + 1) % 5; toneBeep(500, 25); redraw = true; delay(160);
            } else if (digitalRead(DOOM_PIN_BTN_B) == LOW) {
                toneBeep(400, 30);
                while (digitalRead(DOOM_PIN_BTN_B) == LOW) delay(10);
                return;
            } else if (digitalRead(DOOM_PIN_BTN_A) == LOW || digitalRead(DOOM_PIN_BTN_START) == LOW) {
                toneBeep(880, 50);
                while (digitalRead(DOOM_PIN_BTN_A) == LOW || digitalRead(DOOM_PIN_BTN_START) == LOW) delay(10);
                if (sel == 0) {
                    if (DOOM_PIN_AUDIO >= 0) { ledcWrite(DOOM_PIN_AUDIO, 0); ledcDetach(DOOM_PIN_AUDIO); }
                    setCpuFrequencyMhz(240);
                    disp.runFpsBenchmark(true);
                    setCpuFrequencyMhz(80);
                    if (DOOM_PIN_AUDIO >= 0) { ledcAttach(DOOM_PIN_AUDIO, 1000, 8); ledcWrite(DOOM_PIN_AUDIO, 0); }
                    redraw = true;
                } else if (sel == 1) {
                    if (DOOM_PIN_AUDIO >= 0) { ledcWrite(DOOM_PIN_AUDIO, 0); ledcDetach(DOOM_PIN_AUDIO); }
                    disp.runHardwareTest();
                    if (DOOM_PIN_AUDIO >= 0) { ledcAttach(DOOM_PIN_AUDIO, 1000, 8); ledcWrite(DOOM_PIN_AUDIO, 0); }
                    redraw = true;
                } else if (sel == 2) {
                    if (DOOM_PIN_AUDIO >= 0) { ledcWrite(DOOM_PIN_AUDIO, 0); ledcDetach(DOOM_PIN_AUDIO); }
                    setCpuFrequencyMhz(240);
                    disp.runFurmarkTest();
                    setCpuFrequencyMhz(80);
                    if (DOOM_PIN_AUDIO >= 0) { ledcAttach(DOOM_PIN_AUDIO, 1000, 8); ledcWrite(DOOM_PIN_AUDIO, 0); }
                    redraw = true;
                } else if (sel == 3) {
                    if (DOOM_PIN_AUDIO >= 0) { ledcWrite(DOOM_PIN_AUDIO, 0); ledcDetach(DOOM_PIN_AUDIO); }
                    disp.runSoundDemo(DOOM_PIN_AUDIO);
                    if (DOOM_PIN_AUDIO >= 0) { ledcAttach(DOOM_PIN_AUDIO, 1000, 8); ledcWrite(DOOM_PIN_AUDIO, 0); }
                    redraw = true;
                } else {
                    return;
                }
            }
            delay(15);
        }
    }

private:
    static void toneBeep(uint32_t freq, uint32_t ms) {
        if (DOOM_PIN_AUDIO < 0) return;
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
        disp.drawMiniBatteryOnGfx();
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
            if (checkExit(disp)) { while (checkExit(disp)) delay(10); return; }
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

            // Отправляем только область дороги (114x128), не трогая текст справа!
            for (int y = 0; y < 128; y++)
                gfx->draw16bitRGBBitmap(0, y, fb + y * DOOM_PANEL_W, 114, 1);

            if (score != lastScore) {
                gfx->fillRect(117, 22, 40, 10, 0x0000);
                gfx->setTextColor(0x07E0); gfx->setCursor(117, 22); gfx->print(score);
                gfx->fillRect(117, 54, 40, 10, 0x0000);
                gfx->setTextColor(0xFFE0); gfx->setCursor(117, 54); gfx->print(best);
                lastScore = score;
            }

            if (crashed) {
                if (best > loadBest("racer")) saveBest("racer", best);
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
            if (checkExit(disp)) { while (checkExit(disp)) delay(10); return; }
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
                    if (collides(curX, curY, curRot)) { if (score > best) { best = score; saveBest("tetris", best); } toneBeep(150, 300); memset(grid, 0, sizeof(grid)); score = 0; lastScore = -1; }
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

            for (int y = 0; y < H * SZ; y++)
                gfx->draw16bitRGBBitmap(ox, oy + y, fb + y * DOOM_PANEL_W, W * SZ, 1);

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
            if (checkExit(disp)) { while (checkExit(disp)) delay(10); return; }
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

            for (int y = 0; y < GH * SZ; y++)
                gfx->draw16bitRGBBitmap(ox, oy + y, fb + y * DOOM_PANEL_W, GW * SZ, 1);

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

        while (true) {
            if (checkExit(disp)) { while (checkExit(disp)) delay(10); return; }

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

            for (int y = 0; y < 115; y++)
                gfx->draw16bitRGBBitmap(0, 13 + y, fb + y * DOOM_PANEL_W, DOOM_PANEL_W, 1);

            if (score != lastScore) {
                gfx->fillRect(22, 3, 84, 9, 0x0000);
                gfx->setTextColor(0x07E0); gfx->setCursor(22, 3); gfx->print(score);
                gfx->setTextColor(0xFFE0); gfx->setCursor(54, 3); gfx->printf("HI:%d", best);
                lastScore = score;
            }
            delay(18);
        }
    }
};
