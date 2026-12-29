#include "helpers.h"

// Grouped orders: key = stallId, value = list of items for that stall
std::map<int, std::vector<OrderItem>> groupedOrders;

// ============================================================
// ORDER GROUPING
// Groups invoice items under key 0 (single receipt print).
// Matches Tillo POS data.items[] format:
// { "name", "qty", "unit_price", "line_total" }
// ============================================================

static double parseJsonDouble(JsonVariant value)
{
    if (value.is<const char *>())
    {
        const char *str = value.as<const char *>();
        return str ? atof(str) : 0.0;
    }
    if (value.is<double>() || value.is<float>() || value.is<long>() || value.is<int>())
    {
        return value.as<double>();
    }
    String s = value.as<String>();
    return s.isEmpty() ? 0.0 : atof(s.c_str());
}

void groupOrders(JsonArray orders)
{
    groupedOrders.clear();
    Serial.println("Grouping Orders!");

    for (JsonObject order : orders)
    {
        OrderItem item;
        item.name = order["name"].as<String>();
        item.quantity = parseJsonDouble(order["qty"]);
        item.price = parseJsonDouble(order["unit_price"]);
        item.lineTotal = parseJsonDouble(order["line_total"]);

        groupedOrders[0].push_back(item);
    }
}

// ============================================================
// PRINT EACH ITEM
// ============================================================

void printEachItem(OrderItem item, int &quantityCount, double &quantityTotal, int &itemCount)
{
    String name = item.name;
    name.toUpperCase();
    double price = item.price;
    int quantity = (int)(item.quantity + 0.5);
    double total = (item.lineTotal > 0.0) ? item.lineTotal : (price * item.quantity);
    printItem(name, quantity, price, total);

    quantityCount += quantity;
    quantityTotal += total;
    itemCount++;

    Serial.printf("Name: %s | Price: %.2f INR | Qty: %.3f | Total: %.2f INR\n",
                  name.c_str(), price, item.quantity, total);
}

// ============================================================
// PRINT GROUPED ORDERS
// Prints the receipt. Atomic delivery marking is performed
// before calling this function.
// ============================================================

bool printGroupedOrders(String orderNumber, String date, String time, String billNo, String userName)
{
    Serial.println("Printing Grouped Orders.");

    if (noPaper())
    {
        Serial.println("Paper Out before starting printGroupedOrders");
        return false;
    }

    for (auto &entry : groupedOrders)
    {
        double quantityTotal = 0;
        int quantityCount = 0;
        int itemCount = 0;

        String stallName = "Counter";
        if (entry.second.empty())
        {
            continue;
        }

        printHeader(date, time, billNo, stallName, userName);

        for (auto &item : entry.second)
        {
            printEachItem(item, quantityCount, quantityTotal, itemCount);
        }

        printFooter(quantityTotal, itemCount, quantityCount);

        if (noPaper())
        {
            sendLog("Paper Out | Order - " + orderNumber);
            return false;
        }
        Serial.printf("itemCount: %d\ntotalQuantity: %d\ngrandTotal: %.2f\n",
                      itemCount, quantityCount, quantityTotal);
    }

    return true;
}

// ============================================================
// OTP GENERATION
// ============================================================

String generateOTP()
{
    uint32_t r = esp_random();
    unsigned long otp = r % 1000000UL;
    char buf[7];
    snprintf(buf, sizeof(buf), "%06lu", otp);
    return String(buf);
}

String generateUniqueOTP(String oldOtp)
{
    String newOtp;
    do
    {
        newOtp = generateOTP();
    } while (newOtp == oldOtp);
    oldOtp = newOtp;
    return newOtp;
}

// ============================================================
// TIMESTAMP PARSING
// ============================================================

String getTimeFromISO(String isoTimestamp)
{
    int tIndex = isoTimestamp.indexOf('T');
    if (tIndex != -1 && isoTimestamp.length() >= tIndex + 6)
    {
        return isoTimestamp.substring(tIndex + 1, tIndex + 6);
    }
    return "";
}

String getDateFromISO(String isoTimestamp)
{
    int tIndex = isoTimestamp.indexOf('T');
    if (tIndex != -1)
    {
        return isoTimestamp.substring(0, tIndex);
    }
    return "";
}

// ============================================================
// TIMING
// ============================================================

unsigned long calculateTimeTaken(unsigned long startTime, unsigned long endTime)
{
    unsigned long resultTime = endTime - startTime;
    resultTime = resultTime / 1000;
    return resultTime;
}

// ============================================================
// API KEY MANAGEMENT
// Replaces old token checking. On boot, checks if an API key
// is stored. If not, enters OTP-based pairing mode.
// If stored, validates it against the backend.
// ============================================================

void checkApiKey()
{
    if (apiKey.isEmpty())
    {
        Serial.println("No API key found in storage. Starting pairing...");
        setupPairing();
    }
    else
    {
        Serial.print("Loaded stored API key: ");
        Serial.println(apiKey);

        // Validate the key is still recognized by the backend
        if (!validateApiKey())
        {
            Serial.println("Stored API key is invalid. Re-pairing...");
            sendLog("API Key invalid. Re-pairing required.");
            displayStatus("API Key Invalid.\nRe-pairing...", 500);
            clearApiKey();
            apiKey = "";
            setupPairing();
        }
    }
}

void requestNewPairing()
{
    apiKey = "";
    clearApiKey();
    displayStatus("API Key Revoked.\nRe-pairing...", 300);
    setupPairing();
    delay(1000);
    ESP.restart();
}

// ============================================================
// DEVICE IDENTIFICATION
// Uses ESP32 chip MAC address as unique device ID.
// ============================================================

String getDeviceId()
{
    uint64_t chipId = ESP.getEfuseMac();
    char id[17];
    snprintf(id, sizeof(id), "%012llX", chipId);
    String deviceId = String(id);
    Serial.println("Esp 32 - " + deviceId);
    return String("Esp 32 - " + deviceId);
}

// ============================================================
// ERROR HANDLERS
// Adapted for Spring Boot response codes.
// ============================================================

void handleFailedResponse(int responseCode, String data)
{
    if (responseCode < 0)
    {
        sendLog("Negative response code - " + String(responseCode));
        displayStatus("WiFi has no internet.\nTry again.", 500);
        return;
    }

    if (responseCode == 401 || responseCode == 403)
    {
        // API key is invalid, revoked, or blocked
        sendLog("API Key Invalid/Blocked: " + String(responseCode));
        requestNewPairing();
        return;
    }

    if (responseCode == 409)
    {
        displayStatus("Already delivered", 500);
        return;
    }

    if (responseCode == 400)
    {
        // Order already completed/fulfilled
        JsonDocument doc;
        DeserializationError error = deserializeJson(doc, data);
        if (!error)
        {
            String message = doc["message"].as<String>();
            if (message.indexOf("already") > -1 || message.indexOf("fulfilled") > -1 || message.indexOf("COMPLETED") > -1)
            {
                displayStatus("Bill Already Printed!", 500);
                return;
            }
        }
        displayStatus("Invalid Request.\nTry again.", 500);
        return;
    }

    if (responseCode == 404)
    {
        displayStatus("Order Not Found!", 500);
        return;
    }

    if (responseCode == 410)
    {
        displayStatus("Order Expired!", 500);
        return;
    }

    if (!(responseCode >= 200 && responseCode < 300))
    {
        Serial.print("Response Code: ");
        Serial.println(responseCode);
        Serial.print("Fetched Data: ");
        Serial.println(data);
        String code = String(responseCode);
        sendLog("Something went wrong: " + code);
        displayStatus("Something went wrong.\nTry again. " + code, 300);
        return;
    }
}

void handleJsonError(DeserializationError error, String data)
{
    sendLog("Order not found! JSON Error: " + String(error.c_str()));
    displayStatus("Order not found!", 500);
    Serial.print("Order not found! JSON Error: ");
    Serial.println(error.c_str());
    Serial.println("Fetched Data: " + data);
    return;
}

void handleEmptyBillNo(String billNo, int responseCode)
{
    String code = String(responseCode);
    sendLog("Bill No Empty: " + code);
    displayStatus("Order not found!", 300);
    return;
}
