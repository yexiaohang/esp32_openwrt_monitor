#pragma once

#include <Arduino.h>
#include <ArduinoJson.h>
#include <WiFiClient.h>
#include <HTTPClient.h>
#include "config.h"

struct RouterStatus {
    bool valid;
    float cpuUsage;
    uint32_t memTotal;
    uint32_t memFree;
    uint32_t memBuffered;
    float memUsage;
    uint32_t uptime;
    uint32_t rxBytes;
    uint32_t txBytes;
    uint32_t rxRate;
    uint32_t txRate;
    float loadAvg1;
    float loadAvg5;
    float loadAvg15;
    int cpuCores;
    int clients;
    String wanIP;
};

class OpenWrtClient {
public:
    void begin();
    bool fetchStatus(RouterStatus &status);

private:
    String _sessionId;
    uint32_t _lastRxBytes = 0;
    uint32_t _lastTxBytes = 0;
    unsigned long _lastFetchTime = 0;
    int _apiMode = 0;
    int _cpuCores = 1;
    uint64_t _prevIdle = 0;
    uint64_t _prevTotal = 0;
    bool _hasProcStat = false;

    String _rpcCall(const String &url, const String &body, bool useBasicAuth);
    String _ubusCall(const String &obj, const String &method, const String &params);
    bool _login();
    bool _readProcStat(float &cpuUsage);
};
