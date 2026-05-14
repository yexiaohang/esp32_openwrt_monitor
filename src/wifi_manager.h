#pragma once

#include <Arduino.h>
#include <WiFi.h>
#include "config.h"

enum WifiState {
    WIFI_STATE_IDLE,
    WIFI_STATE_CONNECTING,
    WIFI_STATE_CONNECTED,
    WIFI_STATE_FAILED
};

class WifiManager {
public:
    void begin();
    void loop();
    bool isConnected();
    String getIP();
    WifiState getState();
    int getConnectAttempts();
    unsigned long getStateTime();

private:
    WifiState _state = WIFI_STATE_IDLE;
    unsigned long _lastAttempt = 0;
    unsigned long _stateStart = 0;
    int _connectAttempts = 0;

    void _startConnect();
};
