#include "display_manager.h"
#include <time.h>
#include <Fonts/FreeSansBold12pt7b.h>
#include <Fonts/FreeSans9pt7b.h>

#define COLOR_BG        0x0000
#define COLOR_WHITE     0xFFFF
#define COLOR_GREEN     0x07E0
#define COLOR_RED       0xF800
#define COLOR_YELLOW    0xFFE0
#define COLOR_CYAN      0x06DF
#define COLOR_ORANGE    0xFD20
#define COLOR_MAGENTA   0xF81F

#define COL_TEXT        0xFFFF
#define COL_LABEL       0x8C71
#define COL_DIM         0x4A49
#define COL_CARD        0x0C43
#define COL_BORDER      0x1CE6
#define COL_BAR_BG      0x18A3
#define COL_HIGHLIGHT   0x2D4B
#define COL_STATUS_BG   0x08A2

#define PAD             4
#define CARD_R          3

void DisplayManager::begin() {
    pinMode(TFT_BLK, OUTPUT);
    digitalWrite(TFT_BLK, LOW);

    SPI.begin(TFT_SCLK, -1, TFT_MOSI, TFT_CS);
    SPI.setFrequency(40000000);

    _tft = new Adafruit_ST7789(TFT_CS, TFT_DC, TFT_RST);
    _tft->init(SCREEN_WIDTH, SCREEN_HEIGHT);
    _tft->setSPISpeed(40000000);
    _tft->setRotation(2);
    _tft->fillScreen(COLOR_BG);

    digitalWrite(TFT_BLK, HIGH);

    for (int i = 0; i < HISTORY_SIZE; i++) {
        _cpuHistory[i] = 0;
        _memHistory[i] = 0;
    }
    _histIdx = 0;
    _histFull = false;
}

uint16_t DisplayManager::_barColor(float ratio) {
    if (ratio > 0.8f) return COLOR_RED;
    if (ratio > 0.5f) return COLOR_YELLOW;
    return COLOR_GREEN;
}

// ─── Boot Screen ────────────────────────────────────────────
void DisplayManager::showBootScreen() {
    _tft->fillScreen(COLOR_BG);

    int cx = SCREEN_WIDTH / 2;
    int cy = SCREEN_HEIGHT / 2;

    _tft->setFont(&FreeSansBold12pt7b);
    _tft->setTextColor(COLOR_CYAN);
    _tft->setCursor(34, cy - 22);
    _tft->print("OpenWrt");

    _tft->setFont(NULL);
    _tft->setTextSize(2);
    _tft->setTextColor(COLOR_WHITE);
    _tft->setCursor(44, cy + 6);
    _tft->print("Monitor");

    _tft->fillRect(cx - 60, cy + 34, 120, 1, COL_DIM);

    _tft->setTextSize(1);
    _tft->setTextColor(COL_DIM);
    _tft->setCursor(56, cy + 42);
    _tft->print("Starting up...");

    _tft->fillCircle(cx - 44, 218, 3, COLOR_GREEN);
    _tft->setTextSize(1);
    _tft->setTextColor(COL_DIM);
    _tft->setCursor(cx - 32, 214);
    _tft->print("ESP32 OWRT MON");
}

// ─── Error Screen ───────────────────────────────────────────
void DisplayManager::showError(const String &msg) {
    _tft->fillScreen(COLOR_BG);

    int cx = SCREEN_WIDTH / 2;

    _tft->drawCircle(cx, 76, 22, COLOR_RED);
    _tft->drawLine(cx - 12, 64, cx + 12, 88, COLOR_RED);
    _tft->drawLine(cx + 12, 64, cx - 12, 88, COLOR_RED);

    _tft->setFont(&FreeSansBold12pt7b);
    _tft->setTextColor(COLOR_RED);
    _tft->setCursor(56, 126);
    _tft->print("ERROR");
    _tft->setFont(NULL);

    _tft->setTextSize(1);
    _tft->setTextColor(COL_LABEL);
    _tft->setCursor(16, 148);
    _tft->print(msg);

    _tft->fillRect(30, 172, 180, 1, COL_DIM);

    _tft->setTextColor(COL_DIM);
    _tft->setCursor(56, 184);
    _tft->print("Check Router");
}

// ─── WiFi Connecting Screen ─────────────────────────────────
void DisplayManager::showConnecting(int attempt, unsigned long elapsed) {
    _tft->fillScreen(COLOR_BG);

    int cx = SCREEN_WIDTH / 2;

    bool ledOn = (millis() / 400) % 2;
    _tft->fillCircle(cx - 50, 72, 4, ledOn ? COLOR_YELLOW : COL_DIM);
    _tft->drawCircle(cx - 50, 72, 4, ledOn ? COLOR_YELLOW : COL_DIM);

    _tft->setTextSize(1);
    _tft->setTextColor(COLOR_YELLOW);
    _tft->setCursor(cx - 38, 68);
    _tft->print("Connecting");

    int dots = (millis() / 300) % 4;
    _tft->setCursor(cx + 28, 68);
    for (int i = 0; i < 4; i++) {
        _tft->setTextColor(i < dots ? COLOR_YELLOW : COL_DIM);
        _tft->print(".");
    }

    _tft->fillRect(cx - 80, 92, 160, 1, COL_DIM);

    char buf[32];
    _tft->setTextColor(COLOR_CYAN);
    _tft->setCursor(cx - 36, 110);
    _tft->print(WIFI_SSID);

    _tft->setTextColor(COL_LABEL);
    _tft->setCursor(cx - 36, 130);
    snprintf(buf, sizeof(buf), "%s:%d", ROUTER_IP, ROUTER_PORT);
    _tft->print(buf);

    _tft->setTextColor(COL_DIM);
    _tft->setCursor(cx - 36, 154);
    snprintf(buf, sizeof(buf), "Attempt %d / 3", attempt + 1);
    _tft->print(buf);

    if (elapsed > 0) {
        _tft->setCursor(cx - 36, 170);
        unsigned long sec = elapsed / 1000;
        snprintf(buf, sizeof(buf), "Elapsed: %lus", sec);
        _tft->print(buf);
    }

    int barX = cx - 86;
    int barY = 194;
    int barW = 172;
    int barH = 6;
    int animPos = (millis() / 40) % (barW * 2);
    int fillEnd = (animPos < barW) ? animPos : (barW * 2 - animPos);
    _tft->fillRoundRect(barX, barY, barW, barH, 2, COL_BAR_BG);
    if (fillEnd > 0) {
        _tft->fillRoundRect(barX, barY, fillEnd, barH, 2, COLOR_CYAN);
    }
}

// ─── Format Helpers ──────────────────────────────────────────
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
    if (d > 0) return String(d) + "d " + String(h) + "h";
    if (h > 0) return String(h) + "h " + String(m) + "m";
    return String(m) + "m";
}

// ─── Sparkline ───────────────────────────────────────────────
void DisplayManager::_drawSparkline(int x, int y, int w, int h, float *data, int len, bool full, uint16_t color, float maxVal) {
    _tft->fillRect(x, y, w, h, COLOR_BG);
    _tft->drawRect(x, y, w, h, COL_BORDER);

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

// ─── Dashboard ───────────────────────────────────────────────
void DisplayManager::_drawDashboard(const RouterStatus &status, bool wifiConnected) {
    if (!_dashInited) {
        _tft->fillScreen(COLOR_BG);
        _dashInited = true;
    }

    // ===== Status Bar =====
    _tft->fillRect(0, 0, SCREEN_WIDTH, 14, COL_STATUS_BG);
    _tft->fillCircle(8, 7, 4, wifiConnected ? COLOR_GREEN : COLOR_RED);
    _tft->setTextSize(1);
    _tft->setTextColor(COLOR_CYAN);
    _tft->setCursor(18, 3);
    _tft->print("OWRT");

    char buf[20];
    _tft->setTextColor(COL_TEXT);
    _tft->setCursor(56, 3);
    snprintf(buf, sizeof(buf), "UP %s", _formatUptime(status.uptime).c_str());
    _tft->print(buf);

    struct tm t;
    if (getLocalTime(&t, 500)) {
        snprintf(buf, sizeof(buf), "%02d:%02d", t.tm_hour, t.tm_min);
        _tft->setTextColor(COL_TEXT);
        _tft->setCursor(SCREEN_WIDTH - 42, 3);
        _tft->print(buf);
    }

    // ===== Helper: draw a metric card =====
    // Each card: colored left accent bar + content
    // Returns next y position after the card
    auto drawCard = [&](int y, const char* label, uint16_t accentColor,
                        float pct, float pctMax, float* hist,
                        uint16_t histColor) -> int {
        int cardH = 50;
        int cardY = y;
        int cardX = PAD;
        int cardW = SCREEN_WIDTH - PAD * 2;

        _tft->fillRoundRect(cardX, cardY, cardW, cardH, CARD_R, COL_CARD);
        _tft->fillRect(cardX + 2, cardY + 4, 3, cardH - 8, accentColor);

        _tft->setTextSize(1);
        _tft->setTextColor(COL_LABEL);
        _tft->setCursor(cardX + 12, cardY + 8);
        _tft->print(label);

        _tft->setFont(&FreeSansBold12pt7b);
        _tft->setTextColor(COL_TEXT);
        _tft->setCursor(cardX + 58, cardY + 24);
        snprintf(buf, sizeof(buf), "%.0f%%", pct);
        _tft->print(buf);
        _tft->setFont(NULL);

        float ratio = pct / pctMax;
        uint16_t barColor = _barColor(ratio);
        int barW = cardW - 62 - 10;
        int barH = 6;
        int barX = cardX + 62;
        int barYc = cardY + 28;
        _tft->fillRoundRect(barX, barYc, barW, barH, 2, COL_BAR_BG);
        int fillW = (int)(barW * ratio + 0.5f);
        if (fillW > barW) fillW = barW;
        if (fillW > 0) {
            _tft->fillRoundRect(barX, barYc, fillW, barH, 2, barColor);
        }

        _drawSparkline(cardX + 12, cardY + 36, cardW - 24, 11, hist, HISTORY_SIZE, _histFull, histColor, pctMax);

        return y + cardH + 2;
    };

    int yPos = 16;

    // CPU card
    float cpuMax = status.cpuCores * 100.0f;
    yPos = drawCard(yPos, "CPU", COLOR_CYAN, status.cpuUsage, cpuMax, _cpuHistory, COLOR_CYAN);

    // MEM card
    yPos = drawCard(yPos, "MEM", COLOR_ORANGE, status.memUsage, 100.0f, _memHistory, COLOR_ORANGE);

    // Network card
    int netY = yPos;
    int netH = 34;
    _tft->fillRoundRect(PAD, netY, SCREEN_WIDTH - PAD * 2, netH, CARD_R, COL_CARD);
    _tft->fillRect(PAD + 2, netY + 4, 3, netH - 8, COLOR_GREEN);

    _tft->setTextSize(1);
    _tft->setTextColor(COL_LABEL);
    _tft->setCursor(PAD + 12, netY + 4);
    _tft->print("NET");

    _tft->setTextColor(COL_TEXT);
    _tft->setCursor(PAD + 12, netY + 18);
    _tft->print("RX ");
    _tft->setTextColor(COLOR_GREEN);
    _tft->print(_formatBytes(status.rxRate) + "/s");

    _tft->setTextColor(COL_TEXT);
    _tft->setCursor(130, netY + 18);
    _tft->print("TX ");
    _tft->setTextColor(COLOR_MAGENTA);
    _tft->print(_formatBytes(status.txRate) + "/s");

    yPos = netY + netH + 2;

    // Info area
    _tft->fillRect(0, yPos, SCREEN_WIDTH, 62, COLOR_BG);

    _tft->setTextSize(1);
    _tft->setTextColor(COL_LABEL);
    _tft->setCursor(8, yPos + 2);
    _tft->print("UP");
    _tft->setTextColor(COL_TEXT);
    _tft->setCursor(30, yPos + 2);
    _tft->print(_formatUptime(status.uptime));

    _tft->setTextColor(COL_LABEL);
    _tft->setCursor(120, yPos + 2);
    _tft->print("Clients");
    _tft->setTextColor(COL_TEXT);
    _tft->setCursor(164, yPos + 2);
    snprintf(buf, sizeof(buf), "%d", status.clients);
    _tft->print(buf);

    _tft->setTextColor(COL_LABEL);
    _tft->setCursor(8, yPos + 20);
    _tft->print("Load");
    _tft->setTextColor(COL_TEXT);
    _tft->setCursor(40, yPos + 20);
    snprintf(buf, sizeof(buf), "%.2f  %.2f  %.2f", status.loadAvg1, status.loadAvg5, status.loadAvg15);
    _tft->print(buf);

    _tft->setTextColor(COL_LABEL);
    _tft->setCursor(8, yPos + 38);
    _tft->print("WAN");
    _tft->setTextColor(COLOR_CYAN);
    _tft->setCursor(40, yPos + 38);
    _tft->print(status.wanIP.length() > 0 ? status.wanIP : "---.---.---.---");

    // Footer
    _tft->fillRect(0, SCREEN_HEIGHT - 10, SCREEN_WIDTH, 10, COLOR_BG);
    _tft->drawFastHLine(0, SCREEN_HEIGHT - 10, SCREEN_WIDTH, COL_DIM);
    _tft->setTextSize(1);
    _tft->setTextColor(COL_DIM);
    _tft->setCursor(38, SCREEN_HEIGHT - 8);
    _tft->print("ESP32 OWRT MON");
}

// ─── Main Update ────────────────────────────────────────────
void DisplayManager::update(const RouterStatus &status, bool wifiConnected) {
    if (status.valid) {
        _cpuHistory[_histIdx] = status.cpuUsage;
        _memHistory[_histIdx] = status.memUsage;
        _histIdx = (_histIdx + 1) % HISTORY_SIZE;
        if (_histIdx == 0) _histFull = true;
        _drawDashboard(status, wifiConnected);
    } else {
        _dashInited = false;
        _tft->fillScreen(COLOR_BG);

        _tft->fillRect(0, 0, SCREEN_WIDTH, 14, COL_STATUS_BG);
        _tft->fillCircle(8, 7, 4, COLOR_GREEN);
        _tft->setTextSize(1);
        _tft->setTextColor(COLOR_CYAN);
        _tft->setCursor(18, 3);
        _tft->print("OWRT");

        bool blinkOn = (millis() / 500) % 2;
        int cx = SCREEN_WIDTH / 2;
        _tft->fillCircle(cx, 90, 6, blinkOn ? COLOR_CYAN : COL_DIM);
        _tft->drawCircle(cx, 90, 6, COL_DIM);

        _tft->setFont(&FreeSansBold12pt7b);
        _tft->setTextColor(COLOR_CYAN);
        _tft->setCursor(42, 126);
        _tft->print("Fetching");
        _tft->setFont(NULL);

        _tft->setTextSize(1);
        _tft->setTextColor(COL_DIM);
        _tft->setCursor(30, 148);
        _tft->print("First data...");

        _tft->fillRect(0, SCREEN_HEIGHT - 10, SCREEN_WIDTH, 10, COLOR_BG);
        _tft->drawFastHLine(0, SCREEN_HEIGHT - 10, SCREEN_WIDTH, COL_DIM);
        _tft->setTextSize(1);
        _tft->setTextColor(COL_DIM);
        _tft->setCursor(38, SCREEN_HEIGHT - 8);
        _tft->print("ESP32 OWRT MON");
    }
}

// ─── Time Update ────────────────────────────────────────────
void DisplayManager::updateTime() {
    struct tm t;
    char buf[8];
    if (getLocalTime(&t, 0)) {
        snprintf(buf, sizeof(buf), "%02d:%02d", t.tm_hour, t.tm_min);
        _tft->fillRect(SCREEN_WIDTH - 46, 0, 46, 14, COL_STATUS_BG);
        _tft->setTextColor(COL_TEXT);
        _tft->setCursor(SCREEN_WIDTH - 42, 3);
        _tft->print(buf);
    }
}

// ─── Display Diagnostics ────────────────────────────────────
void DisplayManager::runDiagnostics() {
    _tft->fillScreen(ST77XX_RED);
    delay(500);
    _tft->fillScreen(ST77XX_GREEN);
    delay(500);
    _tft->fillScreen(ST77XX_BLUE);
    delay(500);
    _tft->fillScreen(COLOR_BG);

    _tft->fillRoundRect(10, 10, 220, 80, CARD_R, COL_CARD);
    _tft->fillRect(12, 14, 3, 72, COLOR_CYAN);

    _tft->setTextSize(1);
    _tft->setTextColor(COLOR_GREEN);
    _tft->setCursor(22, 18);
    _tft->print("ST7789 Init OK");

    _tft->setTextColor(COL_LABEL);
    _tft->setCursor(22, 36);
    _tft->print("CS:     DC:");
    _tft->setTextColor(COL_TEXT);
    _tft->setCursor(42, 36);
    _tft->print(TFT_CS);
    _tft->setCursor(106, 36);
    _tft->print(TFT_DC);

    _tft->setTextColor(COL_LABEL);
    _tft->setCursor(22, 52);
    _tft->print("RST:    BLK:");
    _tft->setTextColor(COL_TEXT);
    _tft->setCursor(46, 52);
    _tft->print(TFT_RST);
    _tft->setCursor(110, 52);
    _tft->print(TFT_BLK);

    _tft->setTextColor(COL_LABEL);
    _tft->setCursor(22, 68);
    _tft->print("SCLK:   MOSI:");
    _tft->setTextColor(COL_TEXT);
    _tft->setCursor(56, 68);
    _tft->print(TFT_SCLK);
    _tft->setCursor(120, 68);
    _tft->print(TFT_MOSI);

    _tft->setTextColor(COL_DIM);
    _tft->setCursor(30, 130);
    _tft->print("Diagnostics OK");
}
