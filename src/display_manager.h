#pragma once

#include <Arduino.h>
#include <Adafruit_GFX.h>
#include <Adafruit_ST7789.h>
#include <SPI.h>
#include "config.h"
#include "openwrt_client.h"
#include "wifi_manager.h"

class DisplayManager {
public:
    void begin();
    void showBootScreen();
    void showError(const String &msg);
    void showConnecting(int attempt, unsigned long elapsed);
    void update(const RouterStatus &status, bool wifiConnected);
    void updateTime();
    void runDiagnostics();

private:
    Adafruit_ST7789* _tft = nullptr;

    float _cpuHistory[HISTORY_SIZE];
    float _memHistory[HISTORY_SIZE];
    int _histIdx = 0;
    bool _histFull = false;
    bool _dashInited = false;

    void _drawPanel(int x, int y, int w, int h, int r);
    void _drawLed(int cx, int cy, int r, uint16_t color);
    void _drawDashboard(const RouterStatus &status, bool wifiConnected);
    void _drawSparkline(int x, int y, int w, int h, float *data, int len, bool full, uint16_t color, float maxVal = 100.0f);
    String _formatBytes(uint32_t bytes);
    String _formatUptime(uint32_t seconds);
    uint16_t _barColor(float ratio);
};
