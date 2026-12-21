#include "bill_bot_system.h"

void setupSystem()
{
    Serial.begin(9600);
    Serial.println("Serial Initialized!");

    setupDisplay();
    setupQrScanner();
    setupPrinter();

    currentVersion = String(FIRMWARE_VERSION);
    saveFirmwareVersion(currentVersion);
    apiKey = readApiKey();

    setupWifi();
    checkFirmwareUpdate();
    sendLog("Firmware Version: " + currentVersion);

    checkApiKey();
    displayStatus("Loading...", 100);

    Serial.println("System Started!");
}

void processScannedOrder(String scannedData)
{
    if (noPaper())
    {
        displayStatus("Sorry,Paper not Available!", 300);
        return;
    }
    displayStatus("QR Scanned.\nPlease wait.", 100);
    unsigned long startTime = millis();

    scannedData.trim();
    Serial.println("Scanned: " + scannedData);

    // Handle test print command
    if (scannedData == "TEST-PRINT")
    {
        displayStatus("Printing Demo Bill.", 100);
        printDemoTest();
        return;
    }

    // ============================================================
    // NEW QR CODE FORMAT
    // The QR code payload IS the order number directly.
    // Example: "ORD-87A3B2D9"
    // No more $PAYMENT_ID$ parsing needed.
    // ============================================================
    String orderNumber = scannedData;

    // Basic validation: must not be empty and should look like an order number
    if (orderNumber.isEmpty())
    {
        displayStatus("Invalid QR Code!", 300);
        return;
    }

    Serial.print("Order Number: ");
    Serial.println(orderNumber);
    unsigned long fetchingStartTime = millis();

    displayStatus("Getting Order Details.\nPlease wait.", 100);

    String fetchedData = getData(orderNumber);

    if (fetchedData.isEmpty())
    {
        Serial.println("Failed to fetch data.");
        sendLog("Fetched Data is Empty.");
        displayStatus("Server busy.Try again later.", 300);
        return;
    }

    int separatorIndex = fetchedData.indexOf(':');
    int responseCode = 0;
    String data = "";

    if (separatorIndex > 0)
    {
        responseCode = fetchedData.substring(0, separatorIndex).toInt();
        data = fetchedData.substring(separatorIndex + 1);
    }

    unsigned long fetchingEndTime = millis();
    unsigned long fetchingTimeTaken = calculateTimeTaken(fetchingStartTime, fetchingEndTime);

    Serial.print("Time Taken for Fetching Data: ");
    Serial.print(fetchingTimeTaken);
    Serial.println(" - seconds");

    if (responseCode >= 200 && responseCode < 300)
    {
        JsonDocument doc;
        DeserializationError error = deserializeJson(doc, data);

        if (error)
        {
            handleJsonError(error, data);
            return;
        }

        // ============================================================
        // NEW JSON STRUCTURE (Spring Boot backend)
        // Fields are at root level — no "data" wrapper.
        // ============================================================

        String billNo = doc["displayOrderId"] | doc["orderNumber"].as<const char *>();
        String createdAt = doc["createdAt"].as<String>();
        String status = doc["status"].as<String>();

        String timeStr = getTimeFromISO(createdAt);
        String dateStr = getDateFromISO(createdAt);

        if (billNo.isEmpty() || billNo == "null")
        {
            // Fallback to orderNumber
            billNo = doc["orderNumber"].as<String>();
        }

        if (billNo.isEmpty() || billNo == "null")
        {
            handleEmptyBillNo(billNo, responseCode);
            return;
        }

        // Robustly extract user name from different possible nested or root-level fields
        String userName = "";
        if (!doc["user"].isNull())
        {
            if (!doc["user"]["name"].isNull())
            {
                userName = doc["user"]["name"].as<String>();
            }
        }
        if (userName.isEmpty() || userName == "null")
        {
            if (!doc["userName"].isNull())
            {
                userName = doc["userName"].as<String>();
            }
        }
        if (userName.isEmpty() || userName == "null")
        {
            if (!doc["customerName"].isNull())
            {
                userName = doc["customerName"].as<String>();
            }
        }
        if (userName.isEmpty() || userName == "null")
        {
            if (!doc["name"].isNull())
            {
                userName = doc["name"].as<String>();
            }
        }
        userName.trim();
        if (userName.equalsIgnoreCase("null"))
        {
            userName = "";
        }
        String fullCustomerName = userName;
        if (!userName.isEmpty())
        {
            userName = truncateCustomerName(userName);
        }

        // ============================================================
        // STATUS MAPPING
        // ============================================================

        if (status == "COMPLETED" || status == "DELIVERED")
        {
            displayStatus("Bill Already Printed!", 500);
            return;
        }

        if (status == "PAID")
        {
            if (noPaper())
            {
                displayStatus("Sorry,Paper not Available!", 300);
                return;
            }

            if (!userName.isEmpty())
            {
                displayStatus("Order for " + userName + "\n" + billNo, 100);
            }
            else
            {
                displayStatus(billNo, 100);
            }

            // Items are at root level: doc["items"]
            JsonArray orderItems = doc["items"];

            if (orderItems.isNull() || orderItems.size() == 0)
            {
                sendLog("No items in order: " + orderNumber);
                displayStatus("Order has no items!", 500);
                return;
            }

            groupOrders(orderItems);
            if (printGroupedOrders(orderNumber, dateStr, timeStr, billNo, fullCustomerName))
            {
                if (!userName.isEmpty())
                {
                    displayStatus("Thank You!\nOrder for " + userName + "\n" + billNo + " Printed!", 100);
                }
                else
                {
                    displayStatus("Thank You!\n" + billNo + " Printed!", 100);
                }
            }
            else
            {
                displayStatus("Sorry,Paper not Available!", 300);
            }

            unsigned long endTime = millis();
            unsigned long totalTimeTaken = calculateTimeTaken(startTime, endTime);
            Serial.print("Total Time taken: ");
            Serial.print(totalTimeTaken);
            Serial.println(" - seconds");
            return;
        }

        // Unknown status
        sendLog("Unknown order status: " + status + " for order: " + orderNumber);
        displayStatus("Order Status: " + status + "\nCannot print.", 500);
    }
    else
    {
        handleFailedResponse(responseCode, data);
        return;
    }
}

void manageSystem()
{
    handleDisplay();

    if (!isWifiConnected())
    {
        displayStatus("WiFi Lost...", 300);
        openConfigPortal("Wi-Fi lost at runtime. Opening portal...", true);
    }

    displayStatus("Ready to Scan!", 100);

    if (isScannerAvailable())
    {
        String scannedData = scanOrderId();
        if (!scannedData.isEmpty())
        {
            processScannedOrder(scannedData);
            clearScannerBuffer();
        }
    }
}
