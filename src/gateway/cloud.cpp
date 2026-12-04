
// Orang 3: MQTT untuk komunikasi dengan Node-RED.
// Modul: 1 (pin core), 2 (task), 7 (MQTT).

#include <WiFi.h>
#include <PubSubClient.h>
#include "secrets.h"
#include "shared.h"

static WiFiClient wifiClient;
static PubSubClient mqtt(wifiClient);

static char topicThresh[96];
static char topicSleep[96];

// ---------- Terapkan perubahan konfigurasi dari MQTT ----------

static void setThreshold(float warn) {
  if (warn < 35.0f || warn > 43.0f) return;

  xSemaphoreTake(cfgMutex, portMAX_DELAY);
  cfg.thresh_warn = warn;
  cfg.thresh_crit = warn + 1.0f;
  xSemaphoreGive(cfgMutex);

  Serial.printf("[cfg] ambang warn=%.1f crit=%.1f\n",
                warn, warn + 1.0f);
}

static void setSleepInterval(uint32_t s) {
  if (s < SLEEP_INTERVAL_MIN_S ||
      s > SLEEP_INTERVAL_MAX_S) return;

  xSemaphoreTake(cfgMutex, portMAX_DELAY);
  cfg.sleep_interval = s;
  xSemaphoreGive(cfgMutex);

  Serial.printf("[cfg] sleep_interval=%lu\n",
                (unsigned long)s);
}

// ---------- MQTT ----------

static const char *statusText(Status_t s) {
  switch (s) {
    case ST_NORMAL:   return "NORMAL";
    case ST_WARNING:  return "WARNING";
    case ST_CRITICAL: return "CRITICAL";
    default:          return "OFFLINE";
  }
}

static void mqttCallback(char *topic, byte *payload,
                         unsigned int len) {
  char buf[24];

  len = min(len, (unsigned int)(sizeof(buf) - 1));
  memcpy(buf, payload, len);
  buf[len] = 0;

  if (strcmp(topic, topicThresh) == 0) {
    setThreshold(atof(buf));
  }
  else if (strcmp(topic, topicSleep) == 0) {
    setSleepInterval((uint32_t)atol(buf));
  }
}

static void mqttPublish(uint8_t id, const char *sub,
                        const char *payload) {
  char topic[96];

  snprintf(topic, sizeof(topic), "%s/%u/%s",
           MQTT_PREFIX, id, sub);

  bool success = mqtt.publish(topic, payload, true);

  Serial.printf("[cloud] publish %s = %s (%s)\n",
                topic, payload,
                success ? "OK" : "FAILED");
}

static void mqttEnsureConnected() {
  static uint32_t lastTry = 0;

  if (mqtt.connected() ||
      millis() - lastTry < 5000) return;

  lastTry = millis();

  char clientId[32];

  snprintf(clientId, sizeof(clientId),
           "cowgw-%08lX",
           (unsigned long)(ESP.getEfuseMac() & 0xFFFFFFFF));

  if (mqtt.connect(clientId)) {
    mqtt.subscribe(topicThresh);
    mqtt.subscribe(topicSleep);

    Serial.println("[cloud] MQTT tersambung");
  }
  else {
    Serial.printf("[cloud] MQTT gagal, rc=%d\n",
                  mqtt.state());
  }
}

// ---------- Kirim data sensor ----------

static void publishData(const GatewayData_t &d) {
  char buf[16];

  if (!isnan(d.temp)) {
    snprintf(buf, sizeof(buf), "%.2f", d.temp);
    mqttPublish(d.id, "temp", buf);
  }

  if (d.act != ACTIVITY_INVALID) {
    snprintf(buf, sizeof(buf), "%u", d.act);
    mqttPublish(d.id, "activity", buf);
  }

  mqttPublish(d.id, "status", statusText(d.status));
}

// ---------- MQTT Task ----------

static void cloudTask(void *) {
  GatewayData_t d;

  snprintf(topicThresh, sizeof(topicThresh),
           "%s/config/threshold_temp", MQTT_PREFIX);

  snprintf(topicSleep, sizeof(topicSleep),
           "%s/config/sleep_interval", MQTT_PREFIX);

  mqtt.setServer(MQTT_BROKER, MQTT_PORT);
  mqtt.setCallback(mqttCallback);

  for (;;) {
    // Tunggu sampai Gateway mendapatkan IP dari router.
    if (!meshStationConnected()) {
      vTaskDelay(pdMS_TO_TICKS(1000));
      continue;
    }

    mqttEnsureConnected();
    mqtt.loop();

    if (mqtt.connected() &&
        xQueueReceive(qCloud, &d, pdMS_TO_TICKS(20))) {

      Serial.printf(
        "[cloud] id=%u temp=%.2f act=%u status=%s\n",
        d.id, d.temp, d.act, statusText(d.status)
      );

      publishData(d);
    }
    else {
      vTaskDelay(pdMS_TO_TICKS(20));
    }
  }
}

void cloudStart() {
  xTaskCreatePinnedToCore(
    cloudTask,
    "cloud",
    10240,
    NULL,
    PRIO_CLOUD,
    NULL,
    CORE_RADIO
  );
}
