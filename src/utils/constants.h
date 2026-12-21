#ifndef Constants_H
#define Constants_H

#include <Arduino.h>

// WiFi
extern const String adminWifiName;
extern const String adminWifiPassword;

// Spring Boot Backend
extern const String serverBaseUrl;
extern const String pairUrl;
extern const String validateUrl;
extern const String orderUrl;
extern const String orderDeliveredUrl;
extern const String logUrl;

// Firmware Version (overrideable at build time via -DFIRMWARE_VERSION=\"x.y.z\")
#ifndef FIRMWARE_VERSION
#define FIRMWARE_VERSION "1.0.0"
#endif

// OTA
extern const String versionUrl;
extern const String firmwareUrl;
extern const String firmwareMd5Url;

// Internet
extern const String internetCheckUrl;

// Hardware Pins
extern int printerRxPin;
extern int printerTxPin;
extern int scannerRxPin;
extern int scannerTxPin;
extern int resetPin;

#endif