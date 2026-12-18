#pragma once
#include <ESP8266WiFi.h>

// Copy to secrets.h and replace all placeholders before uploading.
// Never commit secrets.h. RF codes are intentionally zero; do not operate
// hardware with this example configuration. RF protocol settings are examples.

const char* ssid = "YOUR_WIFI_SSID";
const char* password = "YOUR_WIFI_PASSWORD";
const char* otaHostname = "home-controller";
const char* otaPassword = "YOUR_OTA_PASSWORD";
const char* MQTT_HOST = "mqtt.example.com";
const char* MQTT_USER = "YOUR_MQTT_USERNAME";
const char* MQTT_PASSWORD = "YOUR_MQTT_PASSWORD";
const char* MQTT_CLIENT_ID = "example-controller";
unsigned long DEVICE_CODE = 0;

CodigosComodo escritorio = {
    0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0,
    0, 0, 0,
    1, 350, 24
};

CodigosComodo quartoVic = {
    0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0,
    0, 0, 0,
    1, 350, 24
};

CodigosComodo quartoMae = {
    0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0,
    0, 0, 0,
    1, 350, 24
};

CodigosComodo sala = {
    0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0,
    0, 0, 0,
    1, 350, 24
};


IPAddress local_IP(192, 168, 50, 10);
IPAddress gateway(192, 168, 50, 1);
IPAddress subnet(255, 255, 255, 0);
