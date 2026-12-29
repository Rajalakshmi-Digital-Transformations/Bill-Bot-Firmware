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
        // NEW JSON STRUCTURE (Tillo POS invoice format)
        // All fields are nested under doc["data"].
        // ============================================================
        JsonObject invoice = doc["data"].as<JsonObject>();
        if (invoice.isNull())
        {
            sendLog("Missing data object in order response: " + orderNumber);
            displayStatus("Order not found!", 500);
            return;
        }

        long invoiceId = invoice["invoice_id"] | 0L;
        String billNo = (invoiceId > 0) ? String(invoiceId) : "";
        String createdAt = invoice["created_at"].as<String>();
        String totalStr = invoice["total"].as<String>();
        String paidBy = invoice["paid_by"].as<String>();

        String timeStr = getTimeFromISO(createdAt);
        String dateStr = getDateFromISO(createdAt);

        if (billNo.isEmpty() || billNo == "null")
        {
            handleEmptyBillNo(billNo, responseCode);
            return;
        }

        String userName = invoice["customer_name"].as<String>();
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

        Serial.printf("Invoice #%s | Total: %s | Paid By: %s | Customer: %s\n",
                      billNo.c_str(), totalStr.c_str(), paidBy.c_str(), fullCustomerName.c_str());

        JsonArray orderItems = invoice["items"].as<JsonArray>();
        if (orderItems.isNull() || orderItems.size() == 0)
        {
            sendLog("No items in order: " + orderNumber);
            displayStatus("Order has no items!", 500);
            return;
        }

        if (noPaper())
        {
            displayStatus("Sorry,Paper not Available!", 300);
            return;
        }

        // ============================================================
        // ATOMIC DUPLICATE-SCAN PREVENTION
        // Print/dispense ONLY on HTTP 200 from the delivered endpoint.
        // ============================================================
        int deliveryCode = markOrderDelivered(orderNumber);
        if (deliveryCode == 409)
        {
            displayStatus("Already delivered", 500);
            return;
        }
        if (deliveryCode == 401 || deliveryCode == 403)
        {
            sendLog("API Key Invalid/Blocked: " + String(deliveryCode));
            requestNewPairing();
            return;
        }
        if (deliveryCode == 404)
        {
            displayStatus("Order Not Found!", 500);
            return;
        }
        if (deliveryCode == 410)
        {
            displayStatus("Order Expired!", 500);
            return;
        }
        if (deliveryCode != 200)
        {
            sendLog("Delivery check failed: " + orderNumber + " HTTP " + String(deliveryCode));
            displayStatus("Delivery failed.\nCode: " + String(deliveryCode), 500);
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
