#include "constants.h"

const String adminWifiName = "BILL-BOT";
const String adminWifiPassword = "admin@rit";

// ============================================================
// Spring Boot Backend Configuration
// IMPORTANT: Change this IP to match your backend server's
// local network address. The ESP32 must be on the same network.
// ============================================================
const String serverBaseUrl = "https://cmsapi.rit-services.in";

// Terminal pairing (OTP-based)
const String pairUrl        = serverBaseUrl + "/api/terminals/pair";
// Validate stored API key
const String validateUrl     = serverBaseUrl + "/api/terminals/validate";
// Fetch order details by order number
const String orderUrl        = serverBaseUrl + "/api/terminals/orders/";
// Mark order as delivered (append orderNumber + "/delivered")
const String orderDeliveredUrl = serverBaseUrl + "/api/terminals/orders/";
// Device logging endpoint
const String logUrl          = serverBaseUrl + "/api/device-logs";

// OTA firmware updates (GitHub Releases)
const String versionUrl     = "https://github.com/Rajalakshmi-Digital-Transformations/Bill-Bot-Firmware/releases/latest/download/version.txt";
const String firmwareUrl    = "https://github.com/Rajalakshmi-Digital-Transformations/Bill-Bot-Firmware/releases/latest/download/firmware.bin";
const String firmwareMd5Url = "https://github.com/Rajalakshmi-Digital-Transformations/Bill-Bot-Firmware/releases/latest/download/firmware.md5";

const String internetCheckUrl = "http://clients3.google.com/generate_204";

// Hardware pin configuration
int printerRxPin = 25;
int printerTxPin = 32;
int scannerRxPin = 16;
int scannerTxPin = 17;
int resetPin = 21;
