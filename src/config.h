#pragma once

// ===== WiFi =====
#define WIFI_SSID       "your_wifi_ssid"
#define WIFI_PASSWORD   "your_wifi_password"

// ===== OpenWrt Router =====
#define ROUTER_IP       "192.168.1.1"
#define ROUTER_PORT     80
#define ROUTER_USER     "root"
#define ROUTER_PASS     "your_router_password"

// ===== TFT SPI Pins =====
#define TFT_CS    5
#define TFT_DC    16
#define TFT_RST   17
#define TFT_BLK   22
#define TFT_SCLK  18
#define TFT_MOSI  23

// ===== Display =====
#define SCREEN_WIDTH   240
#define SCREEN_HEIGHT  240

// ===== Timing =====
#define UPDATE_INTERVAL_MS  2000
#define WIFI_TIMEOUT_MS     5000
#define HTTP_TIMEOUT_MS     5000

// ===== History & CPU =====
#define HISTORY_SIZE  24
#define ROUTER_CPU_CORES  4
