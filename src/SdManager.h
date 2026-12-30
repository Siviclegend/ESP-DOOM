#pragma once
#include <Arduino.h>
#include <WiFi.h>
#include <WebServer.h>
#include <SD.h>
#include <vector>
#include "Display.h"
#include "hw_conf.h"

class SdManager {
public:
    static const uint8_t* getCyrGlyph(uint16_t cp) {
        static const uint8_t up[32][5] = {
            {0x7E,0x11,0x11,0x11,0x7E},{0x7F,0x49,0x49,0x49,0x31},{0x7F,0x49,0x49,0x49,0x36},
            {0x7F,0x01,0x01,0x01,0x03},{0x60,0x3E,0x21,0x21,0x7F},{0x7F,0x49,0x49,0x49,0x41},
            {0x77,0x08,0x7F,0x08,0x77},{0x22,0x41,0x49,0x49,0x36},{0x7F,0x10,0x08,0x04,0x7F},
            {0x7E,0x10,0x09,0x04,0x7E},{0x7F,0x08,0x14,0x22,0x41},{0x40,0x3E,0x01,0x01,0x7F},
            {0x7F,0x02,0x0C,0x02,0x7F},{0x7F,0x08,0x08,0x08,0x7F},{0x3E,0x41,0x41,0x41,0x3E},
            {0x7F,0x01,0x01,0x01,0x7F},{0x7F,0x09,0x09,0x09,0x06},{0x3E,0x41,0x41,0x41,0x22},
            {0x01,0x01,0x7F,0x01,0x01},{0x27,0x48,0x48,0x48,0x3F},{0x0E,0x11,0x7F,0x11,0x0E},
            {0x63,0x14,0x08,0x14,0x63},{0x3F,0x20,0x20,0x3F,0x60},{0x07,0x08,0x08,0x08,0x7F},
            {0x7F,0x40,0x7F,0x40,0x7F},{0x3F,0x20,0x3F,0x20,0x7F},{0x01,0x7F,0x48,0x48,0x30},
            {0x7F,0x48,0x30,0x00,0x7F},{0x7F,0x48,0x48,0x30,0x00},{0x22,0x41,0x49,0x49,0x3E},
            {0x7F,0x08,0x3E,0x41,0x3E},{0x46,0x29,0x19,0x09,0x7F}
        };
        static const uint8_t lo[32][5] = {
            {0x20,0x54,0x54,0x54,0x78},{0x3C,0x4A,0x4A,0x4A,0x31},{0x7C,0x54,0x54,0x54,0x28},
            {0x7C,0x04,0x04,0x04,0x0C},{0x60,0x38,0x24,0x24,0x7C},{0x38,0x54,0x54,0x54,0x18},
            {0x6C,0x10,0x7C,0x10,0x6C},{0x44,0x44,0x54,0x54,0x28},{0x7C,0x20,0x10,0x08,0x7C},
            {0x7C,0x20,0x11,0x08,0x7C},{0x7C,0x10,0x28,0x44,0x00},{0x40,0x38,0x04,0x04,0x7C},
            {0x7C,0x08,0x10,0x08,0x7C},{0x7C,0x10,0x10,0x10,0x7C},{0x38,0x44,0x44,0x44,0x38},
            {0x7C,0x04,0x04,0x04,0x7C},{0x7C,0x14,0x14,0x14,0x08},{0x38,0x44,0x44,0x44,0x20},
            {0x04,0x04,0x7C,0x04,0x04},{0x0C,0x50,0x50,0x50,0x3C},{0x18,0x24,0x7E,0x24,0x18},
            {0x44,0x28,0x10,0x28,0x44},{0x3C,0x20,0x20,0x3C,0x60},{0x0C,0x10,0x10,0x10,0x7C},
            {0x7C,0x40,0x7C,0x40,0x7C},{0x3C,0x20,0x3C,0x20,0x7C},{0x04,0x7C,0x48,0x48,0x30},
            {0x7C,0x48,0x30,0x00,0x7C},{0x7C,0x48,0x48,0x30,0x00},{0x28,0x44,0x54,0x54,0x38},
            {0x7C,0x10,0x38,0x44,0x38},{0x48,0x54,0x34,0x14,0x7C}
        };
        static const uint8_t yoUp[5] = {0x7E,0x49,0x4A,0x49,0x42};
        static const uint8_t yoLo[5] = {0x38,0x55,0x54,0x55,0x18};
        if (cp >= 0x0410 && cp <= 0x042F) return up[cp - 0x0410];
        if (cp >= 0x0430 && cp <= 0x044F) return lo[cp - 0x0430];
        if (cp == 0x0401) return yoUp;
        if (cp == 0x0451) return yoLo;
        return nullptr;
    }

    static void printUtf8(Arduino_GFX* gfx, int x, int y, const char* s, uint16_t col, int maxChars = 25) {
        int cx = x, drawn = 0;
        const uint8_t* p = (const uint8_t*)s;
        while (*p && drawn < maxChars) {
            if (*p < 0x80) { gfx->drawChar(cx, y, (unsigned char)*p, col, col); cx += 6; p++; drawn++; }
            else if ((p[0] & 0xE0) == 0xC0 && p[1]) {
                uint16_t cp = ((p[0] & 0x1F) << 6) | (p[1] & 0x3F);
                const uint8_t* g = getCyrGlyph(cp);
                if (g) { for (int c = 0; c < 5; c++) for (int r = 0; r < 7; r++) if (g[c] & (1 << r)) gfx->drawPixel(cx + c, y + r, col); }
                else gfx->drawChar(cx, y, '?', col, col);
                cx += 6; p += 2; drawn++;
            } else if ((p[0] & 0xF0) == 0xE0 && p[1] && p[2]) { gfx->drawChar(cx, y, '-', col, col); cx += 6; p += 3; drawn++; }
            else p++;
        }
    }

    static void showBmpOnScreen(Display &disp, const String &path) {
        auto* gfx = disp.getCanvas(); uint16_t* fb = disp.getBuffer();
        File f = SD.open(path, FILE_READ); if (!f) return;
        uint8_t hdr[54];
        if (f.read(hdr, 54) != 54 || hdr[0] != 'B' || hdr[1] != 'M') {
            f.close(); gfx->fillScreen(0x0000); gfx->setTextColor(0xF800); gfx->setCursor(18, 56); gfx->print("INVALID BMP (24-BIT)"); delay(1200); return;
        }
        uint32_t dataOff = *(uint32_t*)&hdr[10];
        int32_t bmpW = *(int32_t*)&hdr[18], bmpH = *(int32_t*)&hdr[22];
        if (*(uint16_t*)&hdr[28] != 24 || bmpW <= 0 || bmpH == 0) {
            f.close(); gfx->fillScreen(0x0000); gfx->setTextColor(0xF800); gfx->setCursor(14, 56); gfx->print("NEED 24-BIT UNCOMP BMP"); delay(1200); return;
        }
        bool flip = (bmpH > 0); int absH = abs(bmpH), rowStride = ((bmpW * 3 + 3) & ~3);
        uint8_t* rowBuf = (uint8_t*)malloc(rowStride); if (!rowBuf) { f.close(); return; }
        memset(fb, 0, DOOM_PANEL_W * DOOM_PANEL_H * sizeof(uint16_t));
        for (int dy = 0; dy < DOOM_PANEL_H; dy++) {
            int sy = (dy * absH) / DOOM_PANEL_H;
            f.seek(dataOff + (uint32_t)(flip ? (absH - 1 - sy) : sy) * rowStride);
            if (f.read(rowBuf, rowStride) != rowStride) break;
            uint16_t* dstRow = fb + dy * DOOM_PANEL_W;
            for (int dx = 0; dx < DOOM_PANEL_W; dx++) {
                int p = ((dx * bmpW) / DOOM_PANEL_W) * 3;
                dstRow[dx] = ((rowBuf[p + 2] & 0xF8) << 8) | ((rowBuf[p + 1] & 0xFC) << 3) | (rowBuf[p] >> 3);
            }
        }
        free(rowBuf); f.close(); disp.flush();
        while (digitalRead(DOOM_PIN_BTN_B) == HIGH && digitalRead(DOOM_PIN_BTN_A) == HIGH) { disp.checkBatteryGuard(); delay(20); }
        while (digitalRead(DOOM_PIN_BTN_B) == LOW || digitalRead(DOOM_PIN_BTN_A) == LOW) delay(10);
        delay(100);
    }

    static void viewTextFile(Display &disp, const String &path, uint16_t acc, uint16_t hdrBg) {
        auto* gfx = disp.getCanvas(); File tf = SD.open(path, FILE_READ); if (!tf) return;
        size_t maxRead = tf.size() > 65535 ? 65535 : tf.size();
        char* txtBuf = (char*)ps_malloc(maxRead + 16); if (!txtBuf) txtBuf = (char*)malloc(maxRead + 16);
        std::vector<uint16_t> lineStarts; std::vector<uint8_t> lineBytes;
        if (txtBuf) {
            size_t nRead = tf.read((uint8_t*)txtBuf, maxRead); tf.close();
            size_t curStart = 0, k = 0; uint8_t curB = 0, curChars = 0;
            while (k < nRead) {
                uint8_t c = (uint8_t)txtBuf[k];
                if (c == '\r') { if (curB == 0) curStart = k + 1; k++; continue; }
                if (c == '\n') { lineStarts.push_back((uint16_t)curStart); lineBytes.push_back(curB); k++; curStart = k; curB = 0; curChars = 0; continue; }
                size_t step = (c >= 0xC0 && c < 0xE0 && k + 1 < nRead) ? 2 : ((c >= 0xE0 && k + 2 < nRead) ? 3 : 1);
                if (curB == 0) curStart = k;
                curB += step; curChars++; k += step;
                if (curChars >= 24) { lineStarts.push_back((uint16_t)curStart); lineBytes.push_back(curB); curStart = k; curB = 0; curChars = 0; }
            }
            if (curB > 0) { lineStarts.push_back((uint16_t)curStart); lineBytes.push_back(curB); }
        } else tf.close();

        int totalLines = (int)lineStarts.size(), lineOff = 0, maxOff = max(0, totalLines - 10);
        bool rPage = true; char lineTmp[56];
        while (true) {
            disp.checkBatteryGuard();
            if (rPage) {
                gfx->fillScreen(0x0000); gfx->fillRect(0, 0, DOOM_PANEL_W, 14, hdrBg); gfx->drawFastHLine(0, 14, DOOM_PANEL_W, acc);
                gfx->setTextSize(1); printUtf8(gfx, 4, 3, path.substring(1).c_str(), acc, 16);
                gfx->setTextColor(acc); gfx->setCursor(116, 3); gfx->printf("%d/%d", totalLines > 0 ? lineOff + 1 : 0, totalLines);
                if (totalLines == 0) { gfx->setTextColor(0xFFFF); gfx->setCursor(4, 18); gfx->print("(EMPTY FILE)"); }
                else {
                    for (int r = 0; r < 10 && (lineOff + r) < totalLines; r++) {
                        uint8_t bLen = min((uint8_t)52, lineBytes[lineOff + r]);
                        memcpy(lineTmp, txtBuf + lineStarts[lineOff + r], bLen); lineTmp[bLen] = '\0';
                        printUtf8(gfx, 4, 18 + r * 10, lineTmp, 0xFFFF, 24);
                    }
                }
                gfx->setTextColor(0x9CD3); gfx->setCursor(4, 120); gfx->print("U/D:LINE L/R:PG B:EXIT"); rPage = false;
            }
            if (digitalRead(DOOM_PIN_BTN_UP) == LOW) { if (lineOff > 0) { lineOff--; rPage = true; } delay(90); }
            else if (digitalRead(DOOM_PIN_BTN_DOWN) == LOW) { if (lineOff < maxOff) { lineOff++; rPage = true; } delay(90); }
            else if (digitalRead(DOOM_PIN_BTN_LEFT) == LOW) { lineOff = max(0, lineOff - 10); rPage = true; delay(140); }
            else if (digitalRead(DOOM_PIN_BTN_RIGHT) == LOW) { lineOff = min(maxOff, lineOff + 10); rPage = true; delay(140); }
            else if (digitalRead(DOOM_PIN_BTN_B) == LOW) { while (digitalRead(DOOM_PIN_BTN_B) == LOW) delay(10); delay(100); break; }
            delay(15);
        }
        if (txtBuf) free(txtBuf);
    }

    static void runWifiUploadPortal(Display &disp, uint16_t acc, uint16_t hdrBg) {
        auto* gfx = disp.getCanvas();
        gfx->fillScreen(0x0000); gfx->fillRect(0, 0, DOOM_PANEL_W, 16, hdrBg); gfx->drawFastHLine(0, 16, DOOM_PANEL_W, acc);
        gfx->setTextColor(acc); gfx->setTextSize(1); gfx->setCursor(6, 4); gfx->print("WIFI SD UPLOADER");
        gfx->setTextColor(0xFFE0); gfx->setCursor(10, 48); gfx->print("STARTING WIFI AP...");

        WiFi.mode(WIFI_AP); WiFi.softAP("ESP-DOOM-SD", "12345678");
        IPAddress ip = WiFi.softAPIP();
        WebServer server(80);
        static File upFile; static String lastUploaded = "NONE"; static uint32_t upCount = 0;
        bool redraw = true;

        server.on("/", HTTP_GET, [&]() {
            String html = R"raw(<!DOCTYPE html><html><head><meta charset='utf-8'><meta name='viewport' content='width=device-width,initial-scale=1'>
<title>ESP-DOOM SD</title><style>body{background:#111;color:#0f8;font-family:monospace;padding:16px;text-align:center}
input,button,textarea{margin:8px 0;padding:10px;width:92%;max-width:320px;background:#222;color:#fff;border:1px solid #0f8;border-radius:6px;box-sizing:border-box}
button{background:#0f8;color:#000;font-weight:bold;cursor:pointer}</style></head><body>
<h2>ESP-DOOM SD UPLOADER</h2><p>JPG / PNG / WEBP / TXT / WAD</p>
<input type='file' id='f'><br><button onclick='send()'>UPLOAD FILE</button>
<hr style='border-color:#0f8;opacity:.3;margin:14px 0'>
<input type='text' id='tn' placeholder='note.txt' value='note.txt'><br>
<textarea id='tt' rows='4' placeholder='Введите русский или английский текст...'></textarea><br>
<button onclick='sendTxt()'>SAVE TEXT TO SD</button><p id='st'>)raw";
            html += "Uploaded: " + String(upCount) + " (" + lastUploaded + ")";
            html += R"raw(</p><script>
async function send(){
 const inp=document.getElementById('f'),st=document.getElementById('st');
 if(!inp.files.length)return; const file=inp.files[0]; const fd=new FormData();
 if(file.type.startsWith('image/') && !file.name.toLowerCase().endsWith('.bmp')){
  st.innerText='Converting to 160x128 BMP...';
  const img=new Image(); img.src=URL.createObjectURL(file); await img.decode();
  const c=document.createElement('canvas'); c.width=160; c.height=128;
  const ctx=c.getContext('2d'); ctx.drawImage(img,0,0,160,128);
  const d=ctx.getImageData(0,0,160,128).data;
  const buf=new ArrayBuffer(54+160*128*3),v=new DataView(buf),u=new Uint8Array(buf);
  u[0]=66;u[1]=77;v.setUint32(2,buf.byteLength,true);v.setUint32(10,54,true);
  v.setUint32(14,40,true);v.setInt32(18,160,true);v.setInt32(22,128,true);
  v.setUint16(26,1,true);v.setUint16(28,24,true);
  let p=54;
  for(let y=127;y>=0;y--)for(let x=0;x<160;x++){const i=(y*160+x)*4;u[p++]=d[i+2];u[p++]=d[i+1];u[p++]=d[i];}
  const base=file.name.replace(/\.[^.]+$/,'').slice(0,15)+'.bmp';
  fd.append('file',new Blob([buf],{type:'image/bmp'}),base);
 } else { fd.append('file',file,file.name); }
 st.innerText='Uploading...'; await fetch('/upload',{method:'POST',body:fd}); location.reload();
}
async function sendTxt(){
 const txt=document.getElementById('tt').value,st=document.getElementById('st');
 if(!txt.trim())return;
 let nm=(document.getElementById('tn').value.trim()||'note.txt').replace(/[\\/:*?"<>|]/g,'_');
 if(!nm.toLowerCase().endsWith('.txt'))nm+='.txt';
 const fd=new FormData(); fd.append('file',new Blob([txt],{type:'text/plain;charset=utf-8'}),nm);
 st.innerText='Saving text...'; await fetch('/upload',{method:'POST',body:fd}); location.reload();
}
</script></body></html>)raw";
            server.send(200, "text/html", html);
        });

        server.on("/upload", HTTP_POST, [&]() { server.sendHeader("Location", "/"); server.send(303); redraw = true; }, [&]() {
            HTTPUpload& upload = server.upload();
            if (upload.status == UPLOAD_FILE_START) {
                String fn = upload.filename; int sl = max(fn.lastIndexOf('/'), fn.lastIndexOf('\\'));
                if (sl >= 0) fn = fn.substring(sl + 1);
                if (!fn.startsWith("/")) fn = "/" + fn;
                if (SD.exists(fn)) SD.remove(fn);
                upFile = SD.open(fn, FILE_WRITE); lastUploaded = fn.substring(1);
            } else if (upload.status == UPLOAD_FILE_WRITE && upFile) upFile.write(upload.buf, upload.currentSize);
            else if (upload.status == UPLOAD_FILE_END && upFile) { upFile.close(); upCount++; }
        });

        server.begin(); uint32_t lastStaChk = 0; int staCnt = 0;
        while (true) {
            server.handleClient(); disp.checkBatteryGuard();
            if (millis() - lastStaChk > 1000) { lastStaChk = millis(); int c = WiFi.softAPgetStationNum(); if (c != staCnt) { staCnt = c; redraw = true; } }
            if (redraw) {
                gfx->fillScreen(0x0000); gfx->fillRect(0, 0, DOOM_PANEL_W, 16, hdrBg); gfx->drawFastHLine(0, 16, DOOM_PANEL_W, acc);
                gfx->setTextColor(acc); gfx->setTextSize(1); gfx->setCursor(6, 4); gfx->print("WIFI SD UPLOADER"); disp.drawMiniBatteryOnGfx(true);
                gfx->drawRoundRect(5, 20, DOOM_PANEL_W - 10, 46, 4, acc);
                gfx->setTextColor(0xFFFF); gfx->setCursor(10, 25); gfx->print("SSID: ESP-DOOM-SD");
                gfx->setCursor(10, 36); gfx->print("PASS: 12345678");
                gfx->setTextColor(0xFFE0); gfx->setCursor(10, 48); gfx->printf("URL : http://%s", ip.toString().c_str());
                gfx->drawRoundRect(5, 70, DOOM_PANEL_W - 10, 38, 4, 0x2104);
                gfx->setTextColor(0x07E0); gfx->setCursor(10, 75); gfx->printf("CLIENTS: %d   FILES: %lu", staCnt, (unsigned long)upCount);
                gfx->setTextColor(0x9CD3); gfx->setCursor(10, 88); gfx->print("LAST: ");
                printUtf8(gfx, 46, 88, lastUploaded.c_str(), 0x9CD3, 16);
                gfx->setTextColor(0xF800); gfx->setCursor(6, 116); gfx->print("B:STOP WIFI & EXIT"); redraw = false;
            }
            if (digitalRead(DOOM_PIN_BTN_B) == LOW) { while (digitalRead(DOOM_PIN_BTN_B) == LOW) delay(10); break; }
            delay(5);
        }
        server.stop(); WiFi.softAPdisconnect(true); WiFi.mode(WIFI_OFF); delay(100);
    }

    static void runExplorer(Display &disp, bool sdEnabled, uint16_t acc, uint16_t hdrBg) {
        auto* gfx = disp.getCanvas();
        if (!sdEnabled || SD.cardType() == CARD_NONE) {
            gfx->fillScreen(0x0000); gfx->fillRect(0, 0, DOOM_PANEL_W, 16, hdrBg); gfx->drawFastHLine(0, 16, DOOM_PANEL_W, acc);
            gfx->setTextColor(acc); gfx->setTextSize(1); gfx->setCursor(6, 4); gfx->print("SD READER");
            gfx->setTextColor(0xF800); gfx->setCursor(16, 48); gfx->print("SD CARD NOT READY!");
            gfx->setTextColor(0x9CD3); gfx->setCursor(16, 62); gfx->print("ENABLE SD IN SETTINGS");
            gfx->setCursor(6, 116); gfx->print("B:BACK");
            while (digitalRead(DOOM_PIN_BTN_B) == HIGH) { disp.checkBatteryGuard(); delay(15); }
            while (digitalRead(DOOM_PIN_BTN_B) == LOW) delay(10);
            delay(100); return;
        }
        std::vector<String> files;
        auto rescan = [&]() {
            files.clear(); File root = SD.open("/");
            if (root && root.isDirectory()) {
                File f = root.openNextFile();
                while (f) {
                    if (!f.isDirectory()) {
                        String raw = String(f.name()); int sl = raw.lastIndexOf('/');
                        String base = (sl >= 0) ? raw.substring(sl + 1) : raw;
                        if (!base.startsWith(".")) files.push_back("/" + base);
                    }
                    f = root.openNextFile();
                }
            }
        };
        rescan(); int sel = 0, topIdx = 0; bool redraw = true;
        while (true) {
            disp.checkBatteryGuard(); int total = (int)files.size();
            if (sel >= total) sel = (total > 0) ? (total - 1) : 0;
            if (redraw) {
                gfx->fillScreen(0x0000); gfx->fillRect(0, 0, DOOM_PANEL_W, 16, hdrBg); gfx->drawFastHLine(0, 16, DOOM_PANEL_W, acc);
                gfx->setTextColor(acc); gfx->setTextSize(1); gfx->setCursor(6, 4); gfx->printf("SD READER (%d)", total); disp.drawMiniBatteryOnGfx(true);
                if (total == 0) {
                    gfx->setTextColor(0xFFE0); gfx->setCursor(22, 46); gfx->print("SD CARD IS EMPTY");
                    gfx->setTextColor(0x07E0); gfx->setCursor(12, 62); gfx->print("PRESS START FOR WIFI");
                } else {
                    if (sel < topIdx) topIdx = sel;
                    if (sel >= topIdx + 5) topIdx = sel - 4;
                    for (int i = 0; i < 5 && (topIdx + i) < total; i++) {
                        int idx = topIdx + i, y = 21 + i * 18;
                        uint16_t fg = (idx == sel) ? 0x0000 : 0xFFFF;
                        if (idx == sel) gfx->fillRoundRect(5, y - 2, DOOM_PANEL_W - 14, 15, 4, acc);
                        else gfx->drawRoundRect(5, y - 2, DOOM_PANEL_W - 14, 15, 4, 0x2104);
                        printUtf8(gfx, 9, y + 2, files[idx].substring(1).c_str(), fg, 21);
                    }
                }
                gfx->setTextColor(0x9CD3); gfx->setCursor(4, 116); gfx->print("A:OPEN SEL:DEL ST:WIFI"); redraw = false;
            }
            if (total > 0 && digitalRead(DOOM_PIN_BTN_UP) == LOW) { sel = (sel - 1 + total) % total; redraw = true; delay(140); }
            else if (total > 0 && digitalRead(DOOM_PIN_BTN_DOWN) == LOW) { sel = (sel + 1) % total; redraw = true; delay(140); }
            else if (digitalRead(DOOM_PIN_BTN_B) == LOW) { while (digitalRead(DOOM_PIN_BTN_B) == LOW) delay(10); delay(100); return; }
            else if (digitalRead(DOOM_PIN_BTN_START) == LOW) { while (digitalRead(DOOM_PIN_BTN_START) == LOW) delay(10); runWifiUploadPortal(disp, acc, hdrBg); rescan(); redraw = true; }
            else if (total > 0 && digitalRead(DOOM_PIN_BTN_SELECT) == LOW) {
                while (digitalRead(DOOM_PIN_BTN_SELECT) == LOW) delay(10);
                gfx->fillRoundRect(16, 42, 128, 44, 5, 0x8800); gfx->drawRoundRect(16, 42, 128, 44, 5, 0xFFFF);
                gfx->setTextColor(0xFFFF); gfx->setCursor(28, 49); gfx->print("DELETE THIS FILE?");
                gfx->setTextColor(0xFFE0); gfx->setCursor(26, 67); gfx->print("A:YES         B:NO");
                while (true) {
                    if (digitalRead(DOOM_PIN_BTN_A) == LOW) { while (digitalRead(DOOM_PIN_BTN_A) == LOW) delay(10); SD.remove(files[sel]); rescan(); break; }
                    if (digitalRead(DOOM_PIN_BTN_B) == LOW) { while (digitalRead(DOOM_PIN_BTN_B) == LOW) delay(10); break; }
                    delay(15);
                }
                redraw = true;
            } else if (total > 0 && digitalRead(DOOM_PIN_BTN_A) == LOW) {
                while (digitalRead(DOOM_PIN_BTN_A) == LOW) delay(10);
                String low = files[sel]; low.toLowerCase();
                if (low.endsWith(".bmp")) showBmpOnScreen(disp, files[sel]);
                else viewTextFile(disp, files[sel], acc, hdrBg);
                redraw = true;
            }
            delay(15);
        }
    }
};
