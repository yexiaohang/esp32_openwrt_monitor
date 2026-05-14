#include "openwrt_client.h"

void OpenWrtClient::begin() {
    _lastFetchTime = 0;
    _lastRxBytes = 0;
    _lastTxBytes = 0;
    _sessionId = "";
    _apiMode = 0;
    _cpuCores = ROUTER_CPU_CORES;
    _prevIdle = 0;
    _prevTotal = 0;
    _hasProcStat = false;
}

String OpenWrtClient::_rpcCall(const String &url, const String &body) {
    HTTPClient http;
    http.begin(url);
    http.setConnectTimeout(HTTP_TIMEOUT_MS);
    http.setTimeout(HTTP_TIMEOUT_MS);
    http.addHeader("Content-Type", "application/json");

    int code = http.POST(body);
    String payload = "";
    if (code > 0) {
        payload = http.getString();
    }
    http.end();
    return payload;
}

bool OpenWrtClient::_login() {
    String baseUrl = String("http://") + ROUTER_IP + ":" + String(ROUTER_PORT);

    String ubusUrl = baseUrl + "/ubus";
    String body = "{\"jsonrpc\":\"2.0\",\"id\":1,\"method\":\"call\",\"params\":[\"00000000000000000000000000000000\",\"session\",\"login\",{\"username\":\"" + String(ROUTER_USER) + "\",\"password\":\"" + String(ROUTER_PASS) + "\"}]}";
    String resp = _rpcCall(ubusUrl, body);

    if (resp.length() > 0) {
        JsonDocument doc;
        if (!deserializeJson(doc, resp)) {
            JsonArray result = doc["result"];
            if (!result.isNull() && result.size() >= 2) {
                int status = result[0];
                if (status == 0) {
                    const char* token = result[1]["ubus_rpc_session"];
                    if (token && strlen(token) > 5) {
                        _sessionId = String(token);
                        _apiMode = 1;
                        return true;
                    }
                }
            }
        }
    }

    return false;
}

String OpenWrtClient::_ubusCall(const String &obj, const String &method, const String &params) {
    String baseUrl = String("http://") + ROUTER_IP + ":" + String(ROUTER_PORT) + "/ubus";
    String body = "{\"jsonrpc\":\"2.0\",\"id\":1,\"method\":\"call\",\"params\":[\"" + _sessionId + "\",\"" + obj + "\",\"" + method + "\"," + params + "]}";
    return _rpcCall(baseUrl, body);
}

bool OpenWrtClient::_readProcStat(float &cpuUsage) {
    String resp = _ubusCall("file", "read", "{\"path\":\"/proc/stat\"}");
    if (resp.length() == 0) {
        return false;
    }

    JsonDocument doc;
    DeserializationError err = deserializeJson(doc, resp);
    if (err) {
        return false;
    }
    JsonArray result = doc["result"];
    if (result.isNull() || result.size() < 2 || result[0].as<int>() != 0) {
        return false;
    }

    const char* content = result[1]["data"];
    if (!content) {
        return false;
    }

    String data = String(content);
    int nlIdx = data.indexOf('\n');
    if (nlIdx < 0) return false;

    String firstLine = data.substring(0, nlIdx);
    if (!firstLine.startsWith("cpu ")) return false;

    uint64_t user, nice, system, idle, iowait, irq, softirq, steal;
    int parsed = sscanf(firstLine.c_str(), "cpu %llu %llu %llu %llu %llu %llu %llu %llu",
        &user, &nice, &system, &idle, &iowait, &irq, &softirq, &steal);
    if (parsed < 4) return false;

    uint64_t idleAll = idle + iowait;
    uint64_t total = user + nice + system + idle + iowait + irq + softirq + (parsed >= 8 ? steal : 0);

    bool gotDelta = false;
    if (_hasProcStat && _prevTotal > 0) {
        uint64_t dTotal = total - _prevTotal;
        uint64_t dIdle = idleAll - _prevIdle;
        if (dTotal > 0) {
            cpuUsage = (float)(dTotal - dIdle) / (float)dTotal * 100.0f;
            gotDelta = true;
        }
    }
    _prevIdle = idleAll;
    _prevTotal = total;
    _hasProcStat = true;

    int coreCount = 0;
    int pos = nlIdx + 1;
    while (pos < (int)data.length()) {
        int nextLine = data.indexOf('\n', pos);
        String line = (nextLine < 0) ? data.substring(pos) : data.substring(pos, nextLine);
        if (line.startsWith("cpu")) coreCount++;
        else break;
        pos = (nextLine < 0) ? data.length() : nextLine + 1;
    }
    if (coreCount > 0) _cpuCores = coreCount;

    return gotDelta;
}

bool OpenWrtClient::fetchStatus(RouterStatus &status) {
    status = {};
    status.valid = false;

    if (_apiMode == 0) {
        if (!_login()) return false;
    }

    String sysResp = _ubusCall("system", "info", "{}");

    if (sysResp.length() > 0) {
        JsonDocument doc;
        if (!deserializeJson(doc, sysResp)) {
            JsonArray result = doc["result"];
            if (!result.isNull() && result.size() >= 2 && result[0].as<int>() == 0) {
                JsonObject info = result[1];

                if (!info["uptime"].isNull()) {
                    status.uptime = info["uptime"].as<uint32_t>();
                }

                JsonArray load = info["load"];
                if (!load.isNull() && load.size() >= 3) {
                    status.loadAvg1 = load[0].as<float>() / 65536.0f;
                    status.loadAvg5 = load[1].as<float>() / 65536.0f;
                    status.loadAvg15 = load[2].as<float>() / 65536.0f;
                }

                JsonObject memory = info["memory"];
                if (!memory.isNull()) {
                    uint64_t totalBytes = memory["total"].as<uint64_t>();
                    uint64_t freeBytes = memory["free"].as<uint64_t>();
                    uint64_t bufferedBytes = memory["buffered"].as<uint64_t>();

                    uint32_t memTotal = (uint32_t)(totalBytes / 1024 / 1024);
                    uint32_t memFree = (uint32_t)(freeBytes / 1024 / 1024);
                    uint32_t memBuffered = (uint32_t)(bufferedBytes / 1024 / 1024);

                    status.memTotal = memTotal;
                    status.memFree = memFree;
                    status.memBuffered = memBuffered;

                    if (memTotal > 0) {
                        uint32_t used = memTotal - memFree;
                        status.memUsage = (float)used / memTotal * 100.0f;
                    }
                }
            }
        }
    }

    float procCpu = -1;
    if (_readProcStat(procCpu)) {
        status.cpuUsage = procCpu;
        status.cpuCores = _cpuCores;
    } else {
        if (_cpuCores <= 0) _cpuCores = 1;
        status.cpuUsage = status.loadAvg1 * 100.0f;
        status.cpuCores = _cpuCores;
    }

    String netResp = _ubusCall("network.interface", "dump", "{}");

    String wanDevice = "";

    if (netResp.length() > 0) {
        JsonDocument doc;
        if (!deserializeJson(doc, netResp)) {
            JsonArray result = doc["result"];
            if (!result.isNull() && result.size() >= 2 && result[0].as<int>() == 0) {
                JsonArray interfaces = result[1]["interface"];
                if (!interfaces.isNull()) {
                    for (JsonObject iface : interfaces) {
                        const char* name = iface["interface"];
                        if (!name) continue;
                        String ifName = String(name);

                        if (ifName == "wan" || ifName == "wan6") {
                            JsonArray ipv4Arr = iface["ipv4-address"].as<JsonArray>();
                            if (!ipv4Arr.isNull() && ipv4Arr.size() > 0) {
                                const char* ip = ipv4Arr[0]["address"];
                                if (ip) status.wanIP = String(ip);
                            }
                            const char* l3dev = iface["l3_device"];
                            if (l3dev && strlen(l3dev) > 0) {
                                wanDevice = String(l3dev);
                            }
                        }

                    }
                }
            }
        }
    }

    if (wanDevice.length() > 0) {
        String devResp = _ubusCall("network.device", "status", "{\"name\":\"" + wanDevice + "\"}");
        if (devResp.length() > 0 && devResp.indexOf("\"result\":[6]") < 0) {
            JsonDocument doc;
            if (!deserializeJson(doc, devResp)) {
                JsonArray result = doc["result"];
                if (!result.isNull() && result.size() >= 2 && result[0].as<int>() == 0) {
                    JsonObject stats = result[1]["statistics"];
                    if (!stats.isNull()) {
                        uint64_t rxBytes = stats["rx_bytes"].as<uint64_t>();
                        uint64_t txBytes = stats["tx_bytes"].as<uint64_t>();

                        uint32_t rxKB = (uint32_t)(rxBytes / 1024);
                        uint32_t txKB = (uint32_t)(txBytes / 1024);

                        unsigned long now = millis();
                        if (_lastFetchTime > 0) {
                            float elapsed = (now - _lastFetchTime) / 1000.0f;
                            if (elapsed > 0) {
                                status.rxRate = (uint32_t)(((rxKB - _lastRxBytes) * 1024) / elapsed);
                                status.txRate = (uint32_t)(((txKB - _lastTxBytes) * 1024) / elapsed);
                            }
                        }
                        status.rxBytes = (uint32_t)(rxBytes & 0xFFFFFFFF);
                        status.txBytes = (uint32_t)(txBytes & 0xFFFFFFFF);
                        _lastRxBytes = rxKB;
                        _lastTxBytes = txKB;
                        _lastFetchTime = now;
                    }
                }
            }
        }
    } else {
        String devResp = _ubusCall("network.device", "status", "{\"name\":\"eth1\"}");
        if (devResp.length() > 0 && devResp.indexOf("\"result\":[6]") < 0) {
            JsonDocument doc;
            if (!deserializeJson(doc, devResp)) {
                JsonArray result = doc["result"];
                if (!result.isNull() && result.size() >= 2 && result[0].as<int>() == 0) {
                    JsonObject stats = result[1]["statistics"];
                    if (!stats.isNull()) {
                        uint64_t rxBytes = stats["rx_bytes"].as<uint64_t>();
                        uint64_t txBytes = stats["tx_bytes"].as<uint64_t>();

                        uint32_t rxKB = (uint32_t)(rxBytes / 1024);
                        uint32_t txKB = (uint32_t)(txBytes / 1024);

                        unsigned long now = millis();
                        if (_lastFetchTime > 0) {
                            float elapsed = (now - _lastFetchTime) / 1000.0f;
                            if (elapsed > 0) {
                                status.rxRate = (uint32_t)(((rxKB - _lastRxBytes) * 1024) / elapsed);
                                status.txRate = (uint32_t)(((txKB - _lastTxBytes) * 1024) / elapsed);
                            }
                        }
                        status.rxBytes = (uint32_t)(rxBytes & 0xFFFFFFFF);
                        status.txBytes = (uint32_t)(txBytes & 0xFFFFFFFF);
                        _lastRxBytes = rxKB;
                        _lastTxBytes = txKB;
                        _lastFetchTime = now;
                    }
                }
            }
        }
    }

    String leaseResp = _ubusCall("luci-rpc", "getDHCPLeases", "{}");
    if (leaseResp.length() > 0 && leaseResp.indexOf("\"result\":[6]") < 0) {
        JsonDocument doc;
        if (!deserializeJson(doc, leaseResp)) {
            JsonArray result = doc["result"];
            if (!result.isNull() && result.size() >= 2 && result[0].as<int>() == 0) {
                JsonArray leases = result[1]["dhcp_leases"];
                if (!leases.isNull()) {
                    status.clients = leases.size();
                }
            }
        }
    }

    status.valid = (status.memTotal > 0);
    return status.valid;
}
