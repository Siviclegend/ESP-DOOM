#include <SD.h>
#include <WiFi.h>
#include <FS.h>
#include <LittleFS.h>
#include "hw_conf.h"
#include "Display.h"
#include "MiniGames.h"
#include "Achievements.h"
#include <DoomGlue.h>
#include <DoomSound.h>
#include <IDoomPCMOutput.h>
#include <SimpleButtons.h>

extern "C" {
#include <doomgeneric_fs.h>
extern volatile int g_doomQuitRequested;
}

class TimerPwmAudioOutput : public IDoomPCMOutput {
private:
    static constexpr size_t BUF_SIZE = 4096;
    static volatile uint8_t _buf[BUF_SIZE];
    static volatile size_t _head;
    static volatile size_t _tail;
    static int _sPin;
    hw_timer_t* _timer = nullptr;

    static void ARDUINO_ISR_ATTR onTimer() {
        size_t t = _tail;
        if (t != _head) {
            ledcWrite(_sPin, _buf[t]);
            _tail = (t + 1) % BUF_SIZE;
        }
    }

public:
    TimerPwmAudioOutput(int pin) { _sPin = pin; }

    bool begin(uint32_t sampleRate) override {
        if (_sPin < 0) return false;
        _head = 0; _tail = 0;
        ledcAttach(_sPin, 62500, 8);
        ledcWrite(_sPin, 128);

        _timer = timerBegin(1000000);
        timerAttachInterrupt(_timer, &onTimer);
        timerAlarm(_timer, 1000000UL / sampleRate, true, 0);
        return true;
    }

    void write(const int16_t *samples, size_t count) override {
        for (size_t i = 0; i < count; i++) {
            size_t nextHead = (_head + 1) % BUF_SIZE;
            uint32_t t0 = millis();
            while (nextHead == _tail) {
                vTaskDelay(1);
                if (millis() - t0 > 50) return;
            }
            int32_t pwm = ((int32_t)samples[i] * 2 + 32768) >> 8;
            if (pwm < 0) pwm = 0;
            if (pwm > 255) pwm = 255;
            _buf[_head] = (uint8_t)pwm;
            _head = nextHead;
        }
    }

    void end() override {
        if (_timer) { timerEnd(_timer); _timer = nullptr; }
        if (_sPin >= 0) { ledcWrite(_sPin, 0); ledcDetach(_sPin); }
    }
};

volatile uint8_t TimerPwmAudioOutput::_buf[TimerPwmAudioOutput::BUF_SIZE];
volatile size_t TimerPwmAudioOutput::_head = 0;
volatile size_t TimerPwmAudioOutput::_tail = 0;
int TimerPwmAudioOutput::_sPin = -1;

static Display display;
static TimerPwmAudioOutput audio(DOOM_PIN_AUDIO);
static SimpleButtons input(
    DOOM_PIN_BTN_UP, DOOM_PIN_BTN_DOWN, DOOM_PIN_BTN_LEFT, DOOM_PIN_BTN_RIGHT,
    DOOM_PIN_BTN_A, DOOM_PIN_BTN_B, DOOM_PIN_BTN_START, DOOM_PIN_BTN_SELECT);

static bool sdOk = false;
static SPIClass sdSPI(FSPI);

static void syncSdCardState() {
    if (MiniGames::sdEnabledRef() && !sdOk) {
        sdSPI.begin(DOOM_PIN_SD_SCK, DOOM_PIN_SD_MISO, DOOM_PIN_SD_MOSI, DOOM_PIN_SD_CS);
        sdOk = SD.begin(DOOM_PIN_SD_CS, sdSPI, 40000000);
        if (!sdOk) {
            SD.end();
            sdOk = SD.begin(DOOM_PIN_SD_CS, sdSPI, 20000000);
        }
        if (sdOk) SD.mkdir("/savegame");
    } else if (!MiniGames::sdEnabledRef() && sdOk) {
        SD.end();
        sdOk = false;
    }
}

static void launchMenuAndDoom() {
    static String chosenWad;
    static String chosenPwad;

    while (true) {
        MiniGames::runArcadeLoop(display);
        syncSdCardState();

        bool useSd = false;
        chosenWad = display.selectWadMenu(LittleFS, sdOk ? &SD : nullptr, useSd, chosenPwad);
        if (chosenWad.length() > 0) {
            g_doomQuitRequested = 0;
            DG_Display = &display;
            DG_Input = &input;
            DG_PCM = &audio;
            display.getCanvas()->fillScreen(0x0000);
            DG_FS = useSd ? (fs::FS*)&SD : (fs::FS*)&LittleFS;
            Achievements::recordPlaySeconds(1, true);
            DoomGlue_Begin(chosenWad.c_str(), chosenPwad.length() > 0 ? chosenPwad.c_str() : nullptr);
            return;
        }
    }
}

void setup() {
    setCpuFrequencyMhz(240);
    WiFi.mode(WIFI_OFF);
    btStop();
    Serial.begin(115200);
    if (!display.begin()) { while (true) delay(1000); }
    input.begin();
    Achievements::onBoot();
    if (digitalRead(DOOM_PIN_BTN_START) == LOW) {
        display.runFpsBenchmark();
    } else if (digitalRead(DOOM_PIN_BTN_A) == LOW) {
        display.runHardwareTest();
    }
    if (!LittleFS.begin(true)) { while (true) delay(1000); }
    LittleFS.mkdir("/savegame");

    syncSdCardState();
    display.showBootSplash(DOOM_PIN_AUDIO);
    launchMenuAndDoom();
}

void loop() {
    if (g_doomQuitRequested) {
        DoomGlue_Shutdown();
        audio.end();
        g_doomQuitRequested = 0;
        display.getCanvas()->fillScreen(0x0000);
        launchMenuAndDoom();
        return;
    }
    static uint32_t _lastSt = millis();
    if (millis() - _lastSt >= 60000) { _lastSt = millis(); Achievements::recordPlaySeconds(60, true); }
    DoomGlue_Tick();
}
