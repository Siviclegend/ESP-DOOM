#pragma once

#include <Arduino_GFX_Library.h>
#include <string.h>
#include <IDoomDisplay.h>
#include "hw_conf.h"

class Display : public IDoomDisplay
{
public:

    bool begin() override
    {
        if (DOOM_PIN_LCD_BLK >= 0)
        {
            pinMode(DOOM_PIN_LCD_BLK, OUTPUT);
            digitalWrite(DOOM_PIN_LCD_BLK, HIGH);
        }

        _bus = new Arduino_ESP32SPI(
            DOOM_PIN_LCD_DC,
            DOOM_PIN_LCD_CS,
            DOOM_PIN_LCD_SCK,
            DOOM_PIN_LCD_MOSI,
            -1, HSPI);

        _gfx = new Arduino_ST7735(_bus, DOOM_PIN_LCD_RST, 3, false, 128, 160, 0, 0, 0, 0, false);

        if (!_gfx->begin(40000000))
            return false;

        _gfx->invertDisplay(false);
        _gfx->fillScreen(0x0000);

        // Выделяем быстрый буфер во внутренней SRAM (всего 40 КБ!) вместо медленной PSRAM
        _fb = (uint16_t *)heap_caps_malloc(DOOM_PANEL_W * DOOM_PANEL_H * sizeof(uint16_t), MALLOC_CAP_INTERNAL | MALLOC_CAP_DMA);
        if (!_fb)
            _fb = (uint16_t *)malloc(DOOM_PANEL_W * DOOM_PANEL_H * sizeof(uint16_t));

        memset(_fb, 0, DOOM_PANEL_W * DOOM_PANEL_H * sizeof(uint16_t));
        return _fb != nullptr;
    }

    void beginFrame() override {}

    void writeRow(int x, int y, const uint16_t* rgb565, int count) override
    {
        memcpy(_fb + y * DOOM_PANEL_W + x, rgb565, count * sizeof(uint16_t));
    }

    void endFrame() override
    {
        // Прямая пакетная отправка из быстрой внутренней SRAM по DMA!
        _gfx->draw16bitRGBBitmap(0, 0, _fb, DOOM_PANEL_W, DOOM_PANEL_H);
    }

    Arduino_GFX* getCanvas() { return _gfx; }
    int width()  const override { return DOOM_PANEL_W; }
    int height() const override { return DOOM_PANEL_H; }

private:

    Arduino_DataBus* _bus = nullptr;
    Arduino_GFX* _gfx = nullptr;
    uint16_t* _fb = nullptr;
};
