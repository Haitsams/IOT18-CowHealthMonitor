// Orang 2: Gateway sebagai root mesh + jembatan ke router WiFi.
// Terima pesan dari Collar, balas ack berisi interval sleep.
// Modul: 2 (task), 3 (queue), 10 (mesh).
#include <painlessMesh.h>
#include <ArduinoJson.h>
#include "secrets.h"
#include "shared.h"

static Scheduler userScheduler;
static painlessMesh mesh;

bool meshStationConnected() {
  return mesh.getStationIP() != IPAddress(0, 0, 0, 0);
}

static void onReceive(uint32_t from, String &msg) {
  JsonDocument doc;
  if (deserializeJson(doc, msg)) return;
  if (strcmp(doc["type"] | "", "data") != 0) return;

  CollarReading_t r;
  r.id        = doc["id"]   | 0;
  r.temp_x100 = doc["temp"] | TEMP_INVALID;
  r.act       = doc["act"]  | ACTIVITY_INVALID;
  r.ts        = doc["ts"]   | 0;
  Serial.printf("[mesh] dari %lu: id=%u temp=%d act=%u ts=%lu\n",
                (unsigned long)from, r.id, r.temp_x100, r.act, (unsigned long)r.ts);
  xQueueSend(qReading, &r, 0);
  offlineTimerKick();

  // Balas ack dengan interval sleep terkini.
  uint32_t sleepS = SLEEP_INTERVAL_DEFAULT_S;
  if (xSemaphoreTake(cfgMutex, pdMS_TO_TICKS(50))) {
    sleepS = cfg.sleep_interval;
    xSemaphoreGive(cfgMutex);
  }
  JsonDocument ack;
  ack["type"]  = "ack";
  ack["id"]    = r.id;
  ack["sleep"] = sleepS;
  String out;
  serializeJson(ack, out);
  mesh.sendSingle(from, out);
  Serial.printf("[mesh] ack -> %lu sleep=%lu\n", (unsigned long)from, (unsigned long)sleepS);
}

static void meshTask(void *) {
  mesh.setDebugMsgTypes(ERROR | STARTUP);
  // MESH_CHANNEL (protocol.h) harus SAMA dengan channel router 2.4 GHz.
  mesh.init(MESH_PREFIX, MESH_PASSWORD, &userScheduler, MESH_PORT, WIFI_AP_STA, MESH_CHANNEL);
  mesh.stationManual(WIFI_SSID, WIFI_PASS);   // Gateway ikut tersambung ke router (untuk MQTT/Blynk)
  mesh.setHostname("CowGateway");
  mesh.setRoot(true);
  mesh.setContainsRoot(true);
  mesh.onReceive(&onReceive);
  mesh.onNewConnection([](uint32_t id) { Serial.printf("[mesh] node baru: %lu\n", (unsigned long)id); });

  for (;;) {
    mesh.update();
    vTaskDelay(pdMS_TO_TICKS(5));
  }
}

void meshStart() {
  xTaskCreatePinnedToCore(meshTask, "mesh", 8192, NULL, PRIO_MESH, NULL, CORE_RADIO);
}
