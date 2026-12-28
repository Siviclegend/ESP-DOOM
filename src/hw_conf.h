#pragma once

#define DOOM_PIN_LCD_CS    10
#define DOOM_PIN_LCD_DC    13
#define DOOM_PIN_LCD_RST   14
#define DOOM_PIN_LCD_SCK   12
#define DOOM_PIN_LCD_MOSI  11
#define DOOM_PIN_LCD_BLK   9

#define DOOM_PANEL_W       160
#define DOOM_PANEL_H       128

#define DOOM_VIEWPORT_W    160
#define DOOM_VIEWPORT_H    128
#define DOOM_VIEWPORT_X    0
#define DOOM_VIEWPORT_Y    0

#define DOOM_PIN_BTN_UP     4
#define DOOM_PIN_BTN_DOWN   5
#define DOOM_PIN_BTN_LEFT   6
#define DOOM_PIN_BTN_RIGHT  7
#define DOOM_PIN_BTN_A      15
#define DOOM_PIN_BTN_B      16
#define DOOM_PIN_BTN_START  18
#define DOOM_PIN_BTN_SELECT 17

#ifndef DOOM_MUSIC_SYNTH
#define DOOM_MUSIC_SYNTH
#endif
#define DOOM_PIN_AUDIO      1
#define DOOM_WAD_PATH       "/doom1.wad"

#define DOOM_PIN_SD_CS      38
#define DOOM_PIN_SD_MOSI    39
#define DOOM_PIN_SD_SCK     40
#define DOOM_PIN_SD_MISO    41
#ifndef DOOM_PIN_BAT_ADC
#define DOOM_PIN_BAT_ADC 2
#endif

#ifndef DOOM_PIN_IR
#define DOOM_PIN_IR 8
#endif
