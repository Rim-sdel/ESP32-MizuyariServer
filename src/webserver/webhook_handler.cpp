#include "data_struct.h"
#include "pots_handler.h"
#include "secrets.h"
#include <Arduino.h>
#include <ArduinoJson.h>
#include <HTTPClient.h>
#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <cstdint>

enum notifiedType : uint8_t {
  NONE,
  BOTH,
  WATER,
  BATT,
};

uint8_t notified = NONE;

bool buildPayload(char *buf, size_t len, const potData &p) {
  const char *body;
  char content[192];

  if (p.needWater && !p.waterNotified && p.needCharge && !p.chargeNotified) {
    snprintf(content, sizeof(content),
             "🚨🚨🚨 水も電池もない！🚨🚨🚨\\n"
             "**%s**\\n"
             "💧土の水分: %d％ (raw: %d)\\n"
             "🔋バッテリー残量: %f",
             p.name, p.moisture, p.sensorRaw, p.battLev);
    notified = BOTH;
  } else if (p.needWater && !p.waterNotified) {
    snprintf(content, sizeof(content),
             "💧💧💧水切れ！💧💧💧\\n"
             "**%s**\\n"
             "🌱土の水分: %d％ (raw: %d)🌱",
             p.name, p.moisture, p.sensorRaw);
    notified = WATER;
  } else if (p.needCharge && !p.chargeNotified) {
    snprintf(content, sizeof(content),
             "⚡️⚡️⚡️充電切れ！⚡️⚡️⚡️\\n"
             "**%s**\\n"
             "🔋バッテリー残量: %f🔋",
             p.name, p.battLev);
    notified = BATT;
  } else {
    // content[0] = '\0';
    notified = NONE;
    return false;
  }

  snprintf(buf, len, "{\"content\":\"%s\",\"username\":\"水やりウォッチャー\"}", content);
  return true;
}

void setNotifiedResult(const int ID) {
  auto &p = pot[ID];
  switch (notified) {
  case NONE:
    return;
  case BOTH:
    p.waterNotified = true;
    p.chargeNotified = true;
    break;
  case WATER:
    p.waterNotified = true;
    break;
  case BATT:
    p.chargeNotified = true;
    break;
  }
  notified = NONE;

  updateNotifyState(ID);
}

void sendWebHook(const int ID) {
  auto &p = pot[ID];
  if (ID == -1 || (p.waterNotified && p.chargeNotified))
    return;
  if (WiFi.status() == WL_CONNECTED) {
    WiFiClientSecure client;
    client.setInsecure();

    HTTPClient http;
    http.begin(client, String(webhookUrl));
    http.addHeader("Content-Type", "application/json");

    char payload[384];
    if (!buildPayload(payload, sizeof(payload), pot[ID])) {
      http.end();
      return;
    };
    int httpCode = http.POST(payload);

    if (httpCode > 0) {
      Serial.printf("Webhook Send. HTTP code: %d\n", httpCode);
    } else {
      Serial.printf("Webhook failed: %d", httpCode);
      notified = NONE;
    }
    http.end();

    setNotifiedResult(ID);
  }
}
