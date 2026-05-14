#include <Arduino.h>
#include <time.h>
#include "config.h"
#include "wifi_manager.h"
#include "openwrt_client.h"
#include "display_manager.h"

#define NTP_GMT_OFFSET  28800
#define NTP_DAYLIGHT    0
#define TIME_REFRESH_MS 1000

WifiManager wifi;
OpenWrtClient api;
DisplayManager display;

volatile bool fetchRequested = false;
volatile bool fetchDone = false;
volatile bool fetchSuccess = false;
RouterStatus fetchResult;

void fetchTask(void *pvParam) {
    auto *client = (OpenWrtClient *)pvParam;
    while (true) {
        if (fetchRequested) {
            RouterStatus status;
            fetchSuccess = client->fetchStatus(status);
            fetchResult = status;
            fetchRequested = false;
            fetchDone = true;
        }
        vTaskDelay(pdMS_TO_TICKS(10));
    }
}

unsigned long lastUpdate = 0;
unsigned long lastDisplay = 0;
unsigned long lastLedToggle = 0;
unsigned long lastTimeRefresh = 0;
bool wasConnected = false;
bool ntpSynced = false;
bool firstConnect = false;

void setup() {
    pinMode(2, OUTPUT);
    digitalWrite(2, HIGH);
    unsigned long ledBlink = millis();

    display.begin();
    display.runDiagnostics();

    {
        unsigned long t = millis();
        while (millis() - t < 3000) {
            if (millis() - ledBlink > 100) {
                ledBlink = millis();
                digitalWrite(2, !digitalRead(2));
            }
        }
    }

    display.showBootScreen();

    {
        unsigned long t = millis();
        while (millis() - t < 1500) {
            if (millis() - ledBlink > 100) {
                ledBlink = millis();
                digitalWrite(2, !digitalRead(2));
            }
        }
    }

    digitalWrite(2, LOW);

    wifi.begin();
    api.begin();

    xTaskCreatePinnedToCore(fetchTask, "fetch", 8192, &api, 1, NULL, 1);
}

void loop() {
    wifi.loop();

    bool connected = wifi.isConnected();

    if (!connected) {
        if (wasConnected) {
            wasConnected = false;
            firstConnect = false;
            digitalWrite(2, LOW);
            lastDisplay = 0;
        } else if (wifi.getState() == WIFI_STATE_FAILED) {
            digitalWrite(2, LOW);
        } else {
            digitalWrite(2, HIGH);
        }
        if (millis() - lastDisplay > 200) {
            lastDisplay = millis();
            if (wifi.getState() == WIFI_STATE_FAILED) {
                display.showError("WiFi Failed");
            } else {
                display.showConnecting(wifi.getConnectAttempts(), wifi.getStateTime());
            }
        }
    } else {
        if (!wasConnected) {
            wasConnected = true;
            firstConnect = true;
            lastUpdate = 0;
            if (!ntpSynced) {
                configTime(NTP_GMT_OFFSET, NTP_DAYLIGHT, ROUTER_IP);
                ntpSynced = true;
            }
            display.update({}, true);
        }

        if (firstConnect && !fetchRequested && !fetchDone && millis() - lastUpdate > 100) {
            lastUpdate = millis();
            fetchRequested = true;
            firstConnect = false;
        }

        if (millis() - lastLedToggle > 500) {
            lastLedToggle = millis();
            digitalWrite(2, !digitalRead(2));
        }

        if (millis() - lastTimeRefresh > TIME_REFRESH_MS) {
            lastTimeRefresh = millis();
            display.updateTime();
        }

        if (!fetchRequested && !fetchDone && millis() - lastUpdate > UPDATE_INTERVAL_MS) {
            lastUpdate = millis();
            fetchRequested = true;
        }

        if (fetchDone) {
            fetchDone = false;
            if (fetchSuccess) {
                display.update(fetchResult, true);
            } else {
                display.update({}, true);
            }
        }
    }
}
