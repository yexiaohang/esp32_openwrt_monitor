#include "wifi_manager.h"

void WifiManager::begin() {
    WiFi.mode(WIFI_STA);
    WiFi.setAutoReconnect(false);
    _state = WIFI_STATE_IDLE;
    _stateStart = millis();
    _connectAttempts = 0;
}

void WifiManager::loop() {
    switch (_state) {
        case WIFI_STATE_IDLE:
            _startConnect();
            break;

        case WIFI_STATE_CONNECTING:
            if (WiFi.status() == WL_CONNECTED) {
                _state = WIFI_STATE_CONNECTED;
                _stateStart = millis();
                // Serial.printf("[WiFi] Connected, IP: %s\n", WiFi.localIP().toString().c_str());
            } else if (millis() - _stateStart > WIFI_TIMEOUT_MS) {
                _connectAttempts++;
                if (_connectAttempts >= 3) {
                    _state = WIFI_STATE_FAILED;
                    _stateStart = millis();
                    // Serial.println("[WiFi] Connection failed after retries");
                } else {
                    // Serial.printf("[WiFi] Connect timeout, retry %d\n", _connectAttempts);
                    _startConnect();
                }
            }
            break;

        case WIFI_STATE_CONNECTED:
            if (WiFi.status() != WL_CONNECTED) {
                _state = WIFI_STATE_IDLE;
                _connectAttempts = 0;
                // Serial.println("[WiFi] Disconnected");
            }
            break;

        case WIFI_STATE_FAILED:
            if (millis() - _stateStart > 15000) {
                _connectAttempts = 0;
                _state = WIFI_STATE_IDLE;
            }
            break;
    }
}

bool WifiManager::isConnected() {
    return _state == WIFI_STATE_CONNECTED;
}

String WifiManager::getIP() {
    return WiFi.localIP().toString();
}

WifiState WifiManager::getState() {
    return _state;
}

int WifiManager::getConnectAttempts() {
    return _connectAttempts;
}

unsigned long WifiManager::getStateTime() {
    return millis() - _stateStart;
}

void WifiManager::_startConnect() {
    _state = WIFI_STATE_CONNECTING;
    _stateStart = millis();
    // Serial.printf("[WiFi] Connecting to %s\n", WIFI_SSID);
    WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
}
