#ifndef DataBase_H
#define DataBase_H

#include <utils/constants.h>
#include <Arduino.h>
#include <ArduinoJson.h>
#include <HTTPClient.h>
#include <utils/helpers.h>
#include <data/local_data/local_storage.h>
#include <drivers/displays/display_driver.h>
#include <network/internet/wifi_network.h>

// Fetch order details from Spring Boot backend using X-API-KEY auth
// Returns "responseCode:responseBody" string
String getData(String orderNumber);

// Mark an order as delivered (atomic duplicate-scan prevention)
// Returns HTTP response code (200 = print allowed, 409 = already delivered)
int markOrderDelivered(String orderNumber);

// OTP-based pairing with the Spring Boot backend
// Generates OTP, displays on screen, polls /api/terminals/pair
// until admin links the device. Saves received API key to NVS.
void setupPairing();

// Validate stored API key against the backend
bool validateApiKey();

// Send device log to the backend's /api/device-logs endpoint
void sendLog(String message);

#endif