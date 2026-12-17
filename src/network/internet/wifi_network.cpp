#include "wifi_network.h"

WiFiManager wm;

void webServerCallBackIntitial()
{
    displayStatus("Connection for Saved Wi-Fi Failed.", 300);
    displayStatus("Connect to " + adminWifiName + " Wi-Fi for changing System's Wi-Fi.", 100);
}

void webServerCallBackNoInternet()
{
    displayStatus("Wi-Fi has no Internet.", 300);
    displayStatus("Connect to " + adminWifiName + " Wi-Fi for changing System's Wi-Fi.", 100);
}

void webServerCallBackLost()
{
    displayStatus("Wi-Fi Lost.", 300);
    displayStatus("Connect to " + adminWifiName + " Wi-Fi for changing System's Wi-Fi.", 100);
}

void setupWifi()
{
    wm.setWiFiAutoReconnect(true);
    wm.setWebServerCallback(webServerCallBackIntitial);
    wm.setConfigPortalTimeout(180);

    // Serial.println("Connecting to Wi-Fi...");
    displayStatus("Connecting to Wi-Fi...", 300);
    bool res = wm.autoConnect(adminWifiName.c_str(), adminWifiPassword.c_str());

    if (!res)
    {
        // Serial.println("Failed to connect. Restarting ESP...");
        displayStatus("Failed to connect.\nRestarting...", 300);
        ESP.restart();
    }
    else
    {
        WiFi.setTxPower(WIFI_POWER_19_5dBm);
        // Serial.println("Wi-Fi Connected!");
        displayStatus("Wi-Fi Connected!", 300);
    }
}

bool isWifiConnected()
{
    return WiFi.status() == WL_CONNECTED;
}

// bool isWifiNotStrong()
// {
//     long rssi = WiFi.RSSI();
//     if (rssi < -70)
//     {
//         return true;
//     }
//     return false;
// }

long getWifiStrength()
{
    long rssi = WiFi.RSSI() + 10;
    return rssi;
}

void resetCredentials()
{
    Serial.println("Credentials Erased.");
    wm.resetSettings();
}

bool isInternetAvailable()
{
    if (WiFi.status() != WL_CONNECTED)
        return false;

    HTTPClient client;

    client.setTimeout(5000);
    client.begin(internetCheckUrl);

    int statusCode = client.GET();
    client.end();

    // Serial.println(statusCode);
    return statusCode == 204;
}

void openConfigPortal(String reason, bool isLost)
{
    Serial.println(reason);

    wm.setConfigPortalTimeout(180);
    wm.setBreakAfterConfig(false);
    wm.setWebServerCallback(isLost ? webServerCallBackLost : webServerCallBackNoInternet);

    if (!wm.startConfigPortal(adminWifiName.c_str(), adminWifiPassword.c_str()))
    {
        Serial.println("Portal timeout or failed");
    }

    Serial.println("Rebooting after portal...");
    delay(2000);
    ESP.restart();
}