#include "display_manager.h"
#include <time.h>

#define COLOR_BG        0x0000
#define COLOR_WHITE     0xFFFF
#define COLOR_GREEN     0x07E0
#define COLOR_RED       0xF800
#define COLOR_YELLOW    0xFFE0
#define COLOR_CYAN      0x07FF
#define COLOR_ORANGE    0xFD20
#define COLOR_GRAY      0x8410
#define COLOR_DARKGRAY  0x4208
#define COLOR_BLUE      0x001F
#define COLOR_MAGENTA   0xF81F
#define COLOR_BAR_BG    0x2104
// #define MARGIN_R        2
// #define MARGIN_B        2
// #define DRAW_W          (SCREEN_WIDTH - MARGIN_R)
// #define DRAW_H          (SCREEN_HEIGHT - MARGIN_B)
#define DRAW_W          SCREEN_WIDTH
#define DRAW_H          SCREEN_HEIGHT

void DisplayManager::begin() {
    pinMode(TFT_BLK, OUTPUT);
    digitalWrite(TFT_BLK, LOW);

    SPI.begin(TFT_SCLK, -1, TFT_MOSI, TFT_CS);
    SPI.setFrequency(40000000);

    _tft = new Adafruit_ST7735(TFT_CS, TFT_DC, TFT_RST);
    _tft->initR(INITR_MINI160x80);
    _tft->setSPISpeed(40000000);
    _tft->setRotation(1);
    _tft->invertDisplay(true);
    _tft->fillScreen(ST7735_BLACK);

    digitalWrite(TFT_BLK, HIGH);

    for (int i = 0; i < HISTORY_SIZE; i++) {
        _cpuHistory[i] = 0;
        _memHistory[i] = 0;
    }
    _histIdx = 0;
    _histFull = false;
}

uint16_t DisplayManager::_color565(uint8_t r, uint8_t g, uint8_t b) {
    return ((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3);
}

void DisplayManager::showBootScreen() {
    _tft->fillScreen(COLOR_BG);
    _tft->setTextSize(1);
    _tft->setTextColor(COLOR_CYAN);
    _tft->setCursor(20, 20);
    _tft->print("OpenWrt");
    _tft->setCursor(20, 32);
    _tft->print("Monitor");
    _tft->setTextColor(COLOR_GRAY);
    _tft->setCursor(20, 50);
    _tft->print("Booting...");
}

void DisplayManager::showError(const String &msg) {
    _tft->fillScreen(COLOR_BG);
    _tft->setTextSize(1);
    _tft->setTextColor(COLOR_RED);
    _tft->setCursor(8, 28);
    _tft->print("ERROR");
    _tft->setTextColor(COLOR_GRAY);
    _tft->setCursor(8, 43);
    _tft->print(msg);
}

void DisplayManager::showNoWifi() {
    _tft->fillScreen(COLOR_BG);
    _tft->setTextSize(1);
    _tft->setTextColor(COLOR_YELLOW);
    _tft->setCursor(18, 23);
    _tft->print("WiFi...");
    _tft->setTextColor(COLOR_GRAY);
    _tft->setCursor(18, 38);
    _tft->print("Connecting");
}

void DisplayManager::showConnecting(int attempt, unsigned long elapsed) {
    _tft->fillScreen(COLOR_BG);
    _tft->setTextSize(1);

    _tft->setTextColor(COLOR_YELLOW);
    _tft->setCursor(10, 20);
    _tft->print("Connecting");

    int dots = (millis() / 300) % 4;
    for (int i = 0; i < dots; i++) _tft->print(".");

    char buf[24];
    _tft->setTextColor(COLOR_GRAY);
    _tft->setCursor(10, 35);
    snprintf(buf, sizeof(buf), "Attempt %d/3", attempt + 1);
    _tft->print(buf);

    _tft->setCursor(10, 50);
    unsigned long sec = elapsed / 1000;
    snprintf(buf, sizeof(buf), "%lus", sec);
    _tft->print(buf);
}

String DisplayManager::_formatBytes(uint32_t bytes) {
    if (bytes >= 1073741824) return String((float)bytes / 1073741824, 1) + "GB";
    if (bytes >= 1048576) return String((float)bytes / 1048576, 1) + "MB";
    if (bytes >= 1024) return String((float)bytes / 1024, 1) + "KB";
    return String(bytes) + "B";
}

String DisplayManager::_formatUptime(uint32_t seconds) {
    uint32_t d = seconds / 86400;
    uint32_t h = (seconds % 86400) / 3600;
    uint32_t m = (seconds % 3600) / 60;
    if (d > 0) return String(d) + "d" + String(h) + "h";
    if (h > 0) return String(h) + "h" + String(m) + "m";
    return String(m) + "m";
}

void DisplayManager::_drawHeader(bool wifiConnected, uint32_t uptime) {
    _tft->fillRect(0, 0, DRAW_W, 10, COLOR_BG);
    _tft->setTextSize(1);
    _tft->setTextColor(wifiConnected ? COLOR_GREEN : COLOR_RED);
    _tft->setCursor(0, 1);
    _tft->print(wifiConnected ? "W" : "X");
    _tft->setTextColor(COLOR_CYAN);
    _tft->setCursor(8, 1);
    _tft->print("OWRT");

    char buf[12];
    uint32_t sec = uptime;
    if (sec >= 86400)
        snprintf(buf, sizeof(buf), "%ud%uh", sec / 86400, (sec % 86400) / 3600);
    else if (sec >= 3600)
        snprintf(buf, sizeof(buf), "%uh%um", sec / 3600, (sec % 3600) / 60);
    else
        snprintf(buf, sizeof(buf), "%um%us", sec / 60, sec % 60);
    _tft->setTextColor(COLOR_WHITE);
    _tft->setCursor(DRAW_W - 72, 1);
    _tft->print(buf);

    struct tm t;
    if (getLocalTime(&t, 1000)) {
        snprintf(buf, sizeof(buf), "%02d:%02d", t.tm_hour, t.tm_min);
        _tft->setTextColor(COLOR_WHITE);
        _tft->setCursor(DRAW_W - 30, 1);
        _tft->print(buf);
    }
}

void DisplayManager::_drawBar(int x, int y, int w, int h, float pct, float maxPct, uint16_t color) {
    _tft->fillRect(x, y, w, h, COLOR_BAR_BG);
    int fillW = (int)(w * pct / maxPct + 0.5f);
    if (fillW > w) fillW = w;
    if (fillW > 0) {
        _tft->fillRect(x, y, fillW, h, color);
    }
}

void DisplayManager::_drawCPU(float usage, int cores) {
    _tft->fillRect(0, 12, DRAW_W, 14, COLOR_BG);
    _tft->setTextSize(1);
    _tft->setTextColor(COLOR_CYAN);
    _tft->setCursor(0, 13);
    _tft->print("CPU");

    float maxPct = cores * 100.0f;
    char buf[12];
    snprintf(buf, sizeof(buf), "%.0f%%", usage);
    _tft->setTextColor(COLOR_WHITE);
    _tft->setCursor(20, 13);
    _tft->print(buf);

    float ratio = usage / maxPct;
    uint16_t barColor = ratio > 0.8f ? COLOR_RED : (ratio > 0.5f ? COLOR_YELLOW : COLOR_GREEN);
    _drawBar(56, 14, 63, 6, usage, maxPct, barColor);

    _drawMiniGraph(120, 13, 35, 12, _cpuHistory, HISTORY_SIZE, _histFull, COLOR_CYAN, maxPct);
}

void DisplayManager::_drawMemory(float usage, uint32_t total, uint32_t used) {
    _tft->fillRect(0, 26, DRAW_W, 14, COLOR_BG);
    _tft->setTextSize(1);
    _tft->setTextColor(COLOR_ORANGE);
    _tft->setCursor(0, 27);
    _tft->print("MEM");

    char buf[12];
    if (used >= 1024)
        snprintf(buf, sizeof(buf), "%.1fG", used / 1024.0f);
    else
        snprintf(buf, sizeof(buf), "%uM", used);
    _tft->setTextColor(COLOR_WHITE);
    _tft->setCursor(20, 27);
    _tft->print(buf);

    uint16_t barColor = usage > 80 ? COLOR_RED : (usage > 60 ? COLOR_YELLOW : COLOR_GREEN);
    _drawBar(56, 30, 63, 6, usage, 100.0f, barColor);

    _drawMiniGraph(120, 27, 35, 12, _memHistory, HISTORY_SIZE, _histFull, COLOR_ORANGE);
}

void DisplayManager::_drawNetwork(uint32_t rxRate, uint32_t txRate) {
    _tft->fillRect(0, 41, DRAW_W, 12, COLOR_BG);
    _tft->setTextSize(1);

    _tft->setTextColor(COLOR_GREEN);
    _tft->setCursor(0, 42);
    _tft->print("D:");
    _tft->setTextColor(COLOR_WHITE);
    _tft->setCursor(12, 42);
    _tft->print(_formatBytes(rxRate) + "/s");

    _tft->setTextColor(COLOR_MAGENTA);
    _tft->setCursor(83, 42);
    _tft->print("U:");
    _tft->setTextColor(COLOR_WHITE);
    _tft->setCursor(95, 42);
    _tft->print(_formatBytes(txRate) + "/s");
}

void DisplayManager::_drawUptime(uint32_t seconds) {
    _tft->setTextColor(COLOR_GRAY);
    _tft->setCursor(70, 1);
    _tft->print("UP:" + _formatUptime(seconds));
}

void DisplayManager::_drawMiniGraph(int x, int y, int w, int h, float *data, int len, bool full, uint16_t color, float maxVal) {
    _tft->fillRect(x, y, w, h, COLOR_BG);
    _tft->drawRect(x, y, w, h, COLOR_DARKGRAY);

    int count = full ? len : _histIdx;
    if (count < 2) return;

    int start = full ? _histIdx : 0;
    int innerW = w - 2;
    int innerH = h - 3;
    int innerBottom = y + h - 2;
    int innerRight = x + w - 2;

    for (int i = 1; i < count; i++) {
        int idx0 = (start + i - 1) % len;
        int idx1 = (start + i) % len;
        int x0 = x + 1 + (int)((float)(i - 1) / (count - 1) * innerW + 0.5f);
        int x1 = x + 1 + (int)((float)i / (count - 1) * innerW + 0.5f);
        if (x0 > innerRight) x0 = innerRight;
        if (x1 > innerRight) x1 = innerRight;
        int y0 = innerBottom - (int)(data[idx0] / maxVal * innerH + 0.5f);
        int y1 = innerBottom - (int)(data[idx1] / maxVal * innerH + 0.5f);
        if (y0 < y + 1) y0 = y + 1;
        if (y1 < y + 1) y1 = y + 1;
        _tft->drawLine(x0, y0, x1, y1, color);
    }
}

void DisplayManager::markFullRedraw() {
    _needsFullRedraw = true;
}

void DisplayManager::update(const RouterStatus &status, bool wifiConnected) {
    _drawHeader(wifiConnected, status.uptime);
    _tft->fillRect(0, 10, DRAW_W, DRAW_H - 10, COLOR_BG);

    if (status.valid) {
        _cpuHistory[_histIdx] = status.cpuUsage;
        _memHistory[_histIdx] = status.memUsage;
        _histIdx = (_histIdx + 1) % HISTORY_SIZE;
        if (_histIdx == 0) _histFull = true;

        uint32_t memUsed = status.memTotal - status.memFree - status.memBuffered;
        _drawCPU(status.cpuUsage, status.cpuCores);
        _drawMemory(status.memUsage, status.memTotal, memUsed);
        _drawNetwork(status.rxRate, status.txRate);

        _tft->fillRect(0, 54, DRAW_W, 26, COLOR_BG);
        _tft->setTextSize(1);
        _tft->setTextColor(COLOR_WHITE);
        _tft->setCursor(0, 55);
        char buf[24];
        snprintf(buf, sizeof(buf), "L:%.1f %.1f", status.loadAvg1, status.loadAvg5);
        _tft->print(buf);
        _tft->setCursor(83, 55);
        snprintf(buf, sizeof(buf), "C:%d", status.clients);
        _tft->print(buf);

        _tft->setTextColor(COLOR_CYAN);
        _tft->setCursor(0, 66);
        _tft->print("W:");
        _tft->setTextColor(COLOR_WHITE);
        _tft->setCursor(12, 66);
        _tft->print(status.wanIP.length() > 0 ? status.wanIP : "---");
    }
}

void DisplayManager::updateTime() {
    char buf[12];
    struct tm t;
    if (getLocalTime(&t, 0)) {
        _tft->fillRect(DRAW_W - 30, 0, 30, 10, COLOR_BG);
        snprintf(buf, sizeof(buf), "%02d:%02d", t.tm_hour, t.tm_min);
        _tft->setTextColor(COLOR_WHITE);
        _tft->setCursor(DRAW_W - 30, 1);
        _tft->print(buf);
    }
}

void DisplayManager::runDiagnostics() {
    _tft->fillScreen(ST7735_RED);
    delay(500);
    _tft->fillScreen(ST7735_GREEN);
    delay(500);
    _tft->fillScreen(ST7735_BLUE);
    delay(500);
    _tft->fillScreen(COLOR_BG);

    _tft->setTextSize(1);
    _tft->setTextColor(ST7735_WHITE);
    _tft->setCursor(3, 3);
    _tft->print("Display OK");
    _tft->setCursor(3, 18);
    _tft->print("CS:");
    _tft->print(TFT_CS);
    _tft->setCursor(3, 28);
    _tft->print("DC:");
    _tft->print(TFT_DC);
    _tft->setCursor(3, 38);
    _tft->print("RST:");
    _tft->print(TFT_RST);
    _tft->setCursor(3, 48);
    _tft->print("BLK:");
    _tft->print(TFT_BLK);
    _tft->setCursor(3, 60);
    _tft->print("SCLK:");
    _tft->print(TFT_SCLK);
    _tft->setCursor(78, 60);
    _tft->print("MOSI:");
    _tft->print(TFT_MOSI);
}
