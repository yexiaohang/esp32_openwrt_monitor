#pragma once

#include <Arduino.h>
#include <Adafruit_GFX.h>
#include <Adafruit_ST7735.h>
#include <SPI.h>
#include "config.h"
#include "openwrt_client.h"
#include "wifi_manager.h"

class DisplayManager {
public:
    void begin();
    void showBootScreen();
    void showError(const String &msg);
    void showNoWifi();
    void showConnecting(int attempt, unsigned long elapsed);
    void update(const RouterStatus &status, bool wifiConnected);
    void updateTime();
    void markFullRedraw();
    void runDiagnostics();

private:
    Adafruit_ST7735* _tft = nullptr;

    float _cpuHistory[HISTORY_SIZE];
    float _memHistory[HISTORY_SIZE];
    int _histIdx = 0;
    bool _histFull = false;
    bool _needsFullRedraw = true;

    uint16_t _color565(uint8_t r, uint8_t g, uint8_t b);
    void _drawHeader(bool wifiConnected, uint32_t uptime);
    void _drawCPU(float usage, int cores);
    void _drawMemory(float usage, uint32_t total, uint32_t used);
    void _drawNetwork(uint32_t rxRate, uint32_t txRate);
    void _drawUptime(uint32_t seconds);
    void _drawBar(int x, int y, int w, int h, float pct, float maxPct, uint16_t color);
    void _drawMiniGraph(int x, int y, int w, int h, float *data, int len, bool full, uint16_t color, float maxVal = 100.0f);
    String _formatBytes(uint32_t bytes);
    String _formatUptime(uint32_t seconds);
};
