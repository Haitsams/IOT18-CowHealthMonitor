#include <WiFi.h>
#include <PubSubClient.h>
#include "secrets.h"
#include "shared.h"

static WiFiClient wifiClient;
static PubSubClient mqtt(wifiClient);

// topik config, isinya baru dibuat saat cloudTask dimulai
static char topicThresh[96];
static char topicSleep[96];

// setter config dari dashboard, nilai aneh diabaikan biar cfg tidak rusak

static void setThreshold(float warn) {
  if (warn < 35.0f || warn > 43.0f) return;

  xSemaphoreTake(cfgMutex, portMAX_DELAY);
  cfg.thresh_warn = warn;
  cfg.thresh_crit = warn + 1.0f;   // ambang kritis otomatis 1 °C di atas ambang warning
  xSemaphoreGive(cfgMutex);

  Serial.printf("[cfg] ambang warn=%.1f crit=%.1f\n",
                warn, warn + 1.0f);
}

static void setSleepInterval(uint32_t s) {
  if (s < SLEEP_INTERVAL_MIN_S ||
      s > SLEEP_INTERVAL_MAX_S) return;

  xSemaphoreTake(cfgMutex, portMAX_DELAY);
  cfg.sleep_interval = s;          // nanti dibaca mesh_node waktu balas ack ke collar
  xSemaphoreGive(cfgMutex);

  Serial.printf("[cfg] sleep_interval=%lu\n",
                (unsigned long)s);
}

// helper mqtt

// string status ini dicek Node-RED, kalau bukan NORMAL notifikasinya muncul
static const char *statusText(Status_t s) {
  switch (s) {
    case ST_NORMAL:   return "NORMAL";
    case ST_WARNING:  return "WARNING";
    case ST_CRITICAL: return "CRITICAL";
    default:          return "OFFLINE";
  }
}

// dipanggil PubSubClient tiap ada pesan masuk di topik yang disubscribe
static void mqttCallback(char *topic, byte *payload,
                         unsigned int len) {
  char buf[24];

  // payload tidak berakhiran '\0', makanya disalin dulu ke buf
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

// format topiknya <prefix>/<id sapi>/<temp|activity|status>
static void mqttPublish(uint8_t id, const char *sub,
                        const char *payload) {
  char topic[96];

  snprintf(topic, sizeof(topic), "%s/%u/%s",
           MQTT_PREFIX, id, sub);

  // retain true, jadi dashboard yang baru dibuka langsung dapat nilai terakhir
  bool success = mqtt.publish(topic, payload, true);

  Serial.printf("[cloud] publish %s = %s (%s)\n",
                topic, payload,
                success ? "OK" : "FAILED");
}

// reconnect paling cepat 5 detik sekali, biar task tidak macet nunggu broker
static void mqttEnsureConnected() {
  static uint32_t lastTry = 0;

  if (mqtt.connected() ||
      millis() - lastTry < 5000) return;

  lastTry = millis();

  // client id dibuat dari MAC, soalnya broker publik menendang id yang kembar
  char clientId[32];

  snprintf(clientId, sizeof(clientId),
           "cowgw-%08lX",
           (unsigned long)(ESP.getEfuseMac() & 0xFFFFFFFF));

  if (mqtt.connect(clientId)) {
    // setelah reconnect subscribenya hilang, jadi diulang
    mqtt.subscribe(topicThresh);
    mqtt.subscribe(topicSleep);

    Serial.println("[cloud] MQTT tersambung");
  }
  else {
    Serial.printf("[cloud] MQTT gagal, rc=%d\n",
                  mqtt.state());
  }
}

// publish data sensor, yang sensornya error tidak ikut dikirim, status tetap dikirim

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

// task utama cloud

static void cloudTask(void *) {
  GatewayData_t d;

  snprintf(topicThresh, sizeof(topicThresh),
           "%s/config/threshold_temp", MQTT_PREFIX);

  snprintf(topicSleep, sizeof(topicSleep),
           "%s/config/sleep_interval", MQTT_PREFIX);

  mqtt.setServer(MQTT_BROKER, MQTT_PORT);
  mqtt.setCallback(mqttCallback);

  for (;;) {
    // belum dapat IP dari router, data biarkan menumpuk di qCloud dulu
    if (!meshStationConnected()) {
      vTaskDelay(pdMS_TO_TICKS(1000));
      continue;
    }

    mqttEnsureConnected();
    mqtt.loop();   // harus dipanggil terus, kalau tidak callback tidak jalan

    // ambil dari queue hanya saat broker terkoneksi, jadi data tidak langsung terbuang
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
