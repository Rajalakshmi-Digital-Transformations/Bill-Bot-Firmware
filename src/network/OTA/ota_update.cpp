#include "ota_update.h"

namespace
{
  const int OTA_MAX_RETRIES = 2;
  const int OTA_HTTP_TIMEOUT_MS = 30000;
  const size_t OTA_STREAM_CHUNK_SIZE = 1024;
  const uint32_t OTA_READ_STALL_TIMEOUT_MS = 15000;

  String normalizeVersion(String v)
  {
    v.trim();
    v.replace("\"", "");
    v.replace("\r", "");
    v.replace("\n", "");
    if (v.startsWith("v") || v.startsWith("V"))
    {
      v = v.substring(1);
    }
    return v;
  }

  bool parseSemver(const String &raw, int &major, int &minor, int &patch)
  {
    String v = normalizeVersion(raw);
    int firstDot = v.indexOf('.');
    if (firstDot <= 0)
      return false;
    int secondDot = v.indexOf('.', firstDot + 1);
    if (secondDot <= firstDot + 1)
      return false;

    String sMaj = v.substring(0, firstDot);
    String sMin = v.substring(firstDot + 1, secondDot);
    String sPat = v.substring(secondDot + 1);

    // Strip optional pre-release/build suffix (e.g. "1.2.3-beta")
    int suffixIdx = sPat.indexOf('-');
    if (suffixIdx > 0)
      sPat = sPat.substring(0, suffixIdx);
    int plusIdx = sPat.indexOf('+');
    if (plusIdx > 0)
      sPat = sPat.substring(0, plusIdx);

    auto isDigits = [](const String &s) {
      if (s.isEmpty())
        return false;
      for (size_t i = 0; i < s.length(); i++)
      {
        if (!isdigit((unsigned char)s[i]))
          return false;
      }
      return true;
    };

    if (!isDigits(sMaj) || !isDigits(sMin) || !isDigits(sPat))
      return false;

    major = sMaj.toInt();
    minor = sMin.toInt();
    patch = sPat.toInt();
    return true;
  }

  // Returns true only when remote is strictly newer than local
  bool isNewerVersion(const String &remoteVer, const String &localVer)
  {
    int rMaj = 0, rMin = 0, rPat = 0;
    int lMaj = 0, lMin = 0, lPat = 0;

    if (!parseSemver(remoteVer, rMaj, rMin, rPat) ||
        !parseSemver(localVer, lMaj, lMin, lPat))
    {
      Serial.println("[OTA] Invalid semver format. Skipping update.");
      return false;
    }

    if (rMaj != lMaj)
      return rMaj > lMaj;
    if (rMin != lMin)
      return rMin > lMin;
    return rPat > lPat;
  }

  bool isValidMd5(const String &md5)
  {
    if (md5.length() != 32)
      return false;
    for (size_t i = 0; i < 32; i++)
    {
      char c = md5[i];
      bool isHex = (c >= '0' && c <= '9') ||
                   (c >= 'a' && c <= 'f') ||
                   (c >= 'A' && c <= 'F');
      if (!isHex)
        return false;
    }
    return true;
  }

  bool fetchTextFile(const String &url, String &outBody)
  {
    for (int attempt = 1; attempt <= OTA_MAX_RETRIES; attempt++)
    {
      if (WiFi.status() != WL_CONNECTED)
        return false;

      WiFiClientSecure client;
      client.setInsecure();

      HTTPClient http;
      String requestUrl = url + (url.indexOf('?') >= 0 ? "&" : "?") + "t=" + String(millis());

      if (!http.begin(client, requestUrl))
      {
        Serial.printf("[OTA] Attempt %d: http.begin failed for %s\n", attempt, url.c_str());
        continue;
      }

      http.setTimeout(OTA_HTTP_TIMEOUT_MS);
      http.setFollowRedirects(HTTPC_STRICT_FOLLOW_REDIRECTS);
      http.setReuse(false);
      http.addHeader("Cache-Control", "no-cache");
      http.addHeader("User-Agent", "Bill-Bot-ESP32-OTA/" FIRMWARE_VERSION);

      int responseCode = http.GET();
      if (responseCode == HTTP_CODE_OK)
      {
        outBody = http.getString();
        outBody.trim();
        http.end();
        return true;
      }

      Serial.printf("[OTA] Attempt %d: GET %s returned HTTP %d\n", attempt, url.c_str(), responseCode);
      http.end();
      if (attempt < OTA_MAX_RETRIES)
        delay(1000);
    }
    return false;
  }
}

void checkFirmwareUpdate()
{
  if (WiFi.status() != WL_CONNECTED)
  {
    Serial.println("[OTA] WiFi not connected. Skipping update check.");
    return;
  }

  displayStatus("Checking for\nUpdates...", 300);

  String remoteRaw = "";
  if (!fetchTextFile(versionUrl, remoteRaw))
  {
    Serial.println("[OTA] Failed to fetch remote version.");
    displayStatus("Update check failed.\nContinuing...", 600);
    return;
  }

  serverVersion = normalizeVersion(remoteRaw);
  String localVersion = normalizeVersion(currentVersion);

  Serial.printf("[OTA] Current version: %s | Latest release: %s\n", localVersion.c_str(), serverVersion.c_str());

  if (!isNewerVersion(serverVersion, localVersion))
  {
    Serial.println("[OTA] Already up to date.");
    displayStatus("Up to date\nv" + localVersion, 500);
    return;
  }

  displayStatus("New Update v" + serverVersion + "\nDownloading...", 500);

  String expectedMd5 = "";
  String md5Raw = "";
  if (fetchTextFile(firmwareMd5Url, md5Raw))
  {
    md5Raw.trim();
    // Handle formats like "<hash>  firmware.bin" or just "<hash>"
    int spaceIdx = md5Raw.indexOf(' ');
    if (spaceIdx > 0)
      md5Raw = md5Raw.substring(0, spaceIdx);
    md5Raw.toLowerCase();

    if (isValidMd5(md5Raw))
    {
      expectedMd5 = md5Raw;
      Serial.printf("[OTA] Expected MD5: %s\n", expectedMd5.c_str());
    }
    else
    {
      Serial.println("[OTA] Ignoring malformed MD5 file.");
    }
  }
  else
  {
    Serial.println("[OTA] MD5 file not available; proceeding with size verification only.");
  }

  performOTA(expectedMd5);
}

void performOTA(const String &expectedMd5)
{
  for (int attempt = 1; attempt <= OTA_MAX_RETRIES; attempt++)
  {
    if (WiFi.status() != WL_CONNECTED)
    {
      Serial.println("[OTA] WiFi lost during update.");
      return;
    }

    Serial.printf("[OTA] Download attempt %d/%d...\n", attempt, OTA_MAX_RETRIES);

    WiFiClientSecure client;
    client.setInsecure();

    HTTPClient http;
    if (!http.begin(client, firmwareUrl))
    {
      Serial.println("[OTA] Failed to initialize firmware HTTP client.");
      continue;
    }

    http.setTimeout(OTA_HTTP_TIMEOUT_MS);
    http.setFollowRedirects(HTTPC_STRICT_FOLLOW_REDIRECTS);
    http.setReuse(false);
    http.addHeader("Cache-Control", "no-cache");
    http.addHeader("User-Agent", "Bill-Bot-ESP32-OTA/" FIRMWARE_VERSION);

    int responseCode = http.GET();
    if (responseCode != HTTP_CODE_OK)
    {
      Serial.printf("[OTA] Firmware download failed. HTTP %d\n", responseCode);
      http.end();
      if (attempt < OTA_MAX_RETRIES)
        delay(1500);
      continue;
    }

    int firmwareSize = http.getSize();
    if (firmwareSize <= 0)
    {
      Serial.printf("[OTA] Invalid firmware size: %d\n", firmwareSize);
      http.end();
      if (attempt < OTA_MAX_RETRIES)
        delay(1500);
      continue;
    }

    Serial.printf("[OTA] Firmware size: %d bytes\n", firmwareSize);

    if (!Update.begin((size_t)firmwareSize, U_FLASH))
    {
      Serial.printf("[OTA] Update.begin failed. Error: %s\n", Update.errorString());
      displayStatus("Not enough space\nfor update.", 1000);
      http.end();
      return;
    }

    if (!expectedMd5.isEmpty())
    {
      if (!Update.setMD5(expectedMd5.c_str()))
      {
        Serial.println("[OTA] Warning: Update.setMD5 returned false.");
      }
    }

    WiFiClient *stream = http.getStreamPtr();
    uint8_t buffer[OTA_STREAM_CHUNK_SIZE];
    size_t written = 0;
    int lastReportedPercent = -1;
    uint32_t lastDataTime = millis();
    bool failed = false;

    while (written < (size_t)firmwareSize)
    {
      if (WiFi.status() != WL_CONNECTED)
      {
        Serial.println("[OTA] WiFi disconnected mid-download.");
        failed = true;
        break;
      }

      size_t available = stream->available();
      if (available > 0)
      {
        size_t toRead = available > sizeof(buffer) ? sizeof(buffer) : available;
        int bytesRead = stream->readBytes(buffer, toRead);
        if (bytesRead > 0)
        {
          size_t bytesWritten = Update.write(buffer, bytesRead);
          if (bytesWritten != (size_t)bytesRead)
          {
            Serial.printf("[OTA] Flash write error: wrote %u of %d bytes\n", (unsigned)bytesWritten, bytesRead);
            failed = true;
            break;
          }
          written += bytesWritten;
          lastDataTime = millis();

          int percent = (int)((written * 100ULL) / (size_t)firmwareSize);
          if (percent != lastReportedPercent && (percent % 2 == 0 || percent == 100))
          {
            lastReportedPercent = percent;
            displayStatus("Updating v" + serverVersion + "\n" + String(percent) + "%", 0);
            Serial.printf("[OTA] Progress: %d%% (%u/%d)\n", percent, (unsigned)written, firmwareSize);
          }
        }
      }
      else
      {
        if (!http.connected() && written < (size_t)firmwareSize)
        {
          Serial.printf("[OTA] Connection closed early at %u/%d bytes\n", (unsigned)written, firmwareSize);
          failed = true;
          break;
        }
        if (millis() - lastDataTime > OTA_READ_STALL_TIMEOUT_MS)
        {
          Serial.println("[OTA] Download stalled (timeout).");
          failed = true;
          break;
        }
        handleDisplay();
        delay(5);
      }
    }

    http.end();

    if (failed || written != (size_t)firmwareSize)
    {
      Update.abort();
      Serial.printf("[OTA] Attempt %d aborted (%u/%d bytes).\n", attempt, (unsigned)written, firmwareSize);
      if (attempt < OTA_MAX_RETRIES)
      {
        displayStatus("Retrying update...", 1000);
        continue;
      }
      displayStatus("Update failed.\nContinuing...", 1500);
      return;
    }

    if (Update.end(true))
    {
      Serial.println("[OTA] Update verified and applied! Rebooting...");
      saveFirmwareVersion(serverVersion);
      displayStatus("Updated to v" + serverVersion + "\nRebooting...", 1500);
      ESP.restart();
    }
    else
    {
      Serial.printf("[OTA] Update.end failed: %s\n", Update.errorString());
      Update.abort();
      if (attempt < OTA_MAX_RETRIES)
      {
        displayStatus("Verify failed.\nRetrying...", 1000);
        continue;
      }
      displayStatus("Update verify failed.\nContinuing...", 1500);
      return;
    }
  }
}
