#ifndef Helpers_H
#define Helpers_H

#include <Arduino.h>
#include "esp_system.h"
#include <ArduinoJson.h>
#include <drivers/printers/printer_driver.h>
#include <data/local_data/local_storage.h>
#include <data/database/database.h>
#include <utils/dynamics.h>
#include <map>
#include <vector>

// Order item structure — matches Tillo POS invoice backend response
struct OrderItem
{
    String name;         // name from backend
    double quantity;     // qty (parsed from string e.g. "1.000")
    double price;        // unit_price (parsed from string e.g. "40.00")
    double lineTotal;    // line_total (parsed from string e.g. "40.00")
};

// OTP generation
String generateOTP();
String generateUniqueOTP(String oldOtp);

// Timestamp parsing
String getTimeFromISO(String isoTimestamp);
String getDateFromISO(String isoTimestamp);

// Timing
unsigned long calculateTimeTaken(unsigned long startTime, unsigned long endTime);

// API key checking / re-pairing
void checkApiKey();
void requestNewPairing();

// Device identification
String getDeviceId();

// Error handling
void handleFailedResponse(int responseCode, String data);
void handleJsonError(DeserializationError error, String data);
void handleEmptyBillNo(String billNo, int responseCode);

// Order grouping (group items by stall for separate counter prints)
extern std::map<int, std::vector<OrderItem>> groupedOrders;
void groupOrders(JsonArray orders);
bool printGroupedOrders(String orderNumber, String date, String time, String billNo, String userName = "");

#endif