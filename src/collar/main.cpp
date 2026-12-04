#include <Arduino.h>
#include <Wire.h>
#include <math.h>
#include <OneWire.h>
#include <DallasTemperature.h>
#include "painlessMesh.h"
#include <esp_sleep.h>
#include <freertos/FreeRTOS.h>
#include <freertos/queue.h>
#include <freertos/timers.h>
#include "protocol.h"

// Konfigurasi
#ifndef COLLAR_ID
#define COLLAR_ID 1
#endif
#define PIN_SDA 21
#define PIN_SCL 22

#ifndef SAMPLE_PERIOD_MS
#define SAMPLE_PERIOD_MS 50         
#endif
#ifndef WINDOW_MS
#define WINDOW_MS 5000           
#endif
#ifndef ACTIVITY_PER_MG
#define ACTIVITY_PER_MG 0.5f        
#endif
#ifndef RETRY_MS
#define RETRY_MS 1500              
#endif
#ifndef AWAKE_MAX_MS
#define AWAKE_MAX_MS 20000           
#endif

const uint8_t alamatMotion = 0x68;
OneWire oneWire(4);
DallasTemperature sensorSuhu(&oneWire);
bool motionSiap = false;

bool tulisRegister(uint8_t reg, uint8_t nilai) {
  Wire.beginTransmission(alamatMotion);
  Wire.write(reg);
  Wire.write(nilai);
  return Wire.endTransmission() == 0;
}

bool bacaMotion(float &x, float &y, float &z) {
  Wire.beginTransmission(alamatMotion);
  Wire.write(0x3B);
  if (Wire.endTransmission(false) != 0) {
    return false;
  }
  if (Wire.requestFrom(alamatMotion, (uint8_t)6) != 6) {
    while (Wire.available()) {
      Wire.read();
    }
    return false;
  }
  uint8_t data[6];
  for (int i = 0; i < 6; i++) {
    data[i] = Wire.read();
  }
  int16_t rawX = (int16_t)((uint16_t(data[0]) << 8) | data[1]);
  int16_t rawY = (int16_t)((uint16_t(data[2]) << 8) | data[3]);
  int16_t rawZ = (int16_t)((uint16_t(data[4]) << 8) | data[5]);
  x = rawX * (1000.0f / 16384.0f);   // mg
  y = rawY * (1000.0f / 16384.0f);
  z = rawZ * (1000.0f / 16384.0f);
  return true;

}


#define RTC_MAGIC 0xEC0E4D02UL
RTC_DATA_ATTR uint32_t g_rtcMagic = 0;
RTC_DATA_ATTR volatile uint16_t g_sleepIntervalS = SLEEP_INTERVAL_DEFAULT_S;
RTC_DATA_ATTR uint32_t g_uptimeS = 0;

// global
typedef struct {
  int16_t  tempX100;
  uint8_t  activity;
  uint32_t ts;
} SensorData;

Scheduler userScheduler;
painlessMesh mesh;

static QueueHandle_t g_dataQueue;
static TimerHandle_t g_awakeTimer;
static volatile bool g_awakeTimeout = false;
static volatile bool g_ackReceived  = false;
static volatile bool g_sensorDone   = false;

static void awakeTimeoutCb(TimerHandle_t) {
  g_awakeTimeout = true;
}

// sensor
static void sensorTask(void *) {
Wire.begin(PIN_SDA, PIN_SCL, 100000);

bool bangun = tulisRegister(0x6B, 0x00);
vTaskDelay(pdMS_TO_TICKS(100));

bool rentang = tulisRegister(0x1C, 0x00);
  vTaskDelay(pdMS_TO_TICKS(20));

  sensorSuhu.begin();
  sensorSuhu.setResolution(12);
  sensorSuhu.setWaitForConversion(true);
  sensorSuhu.requestTemperatures();            
  float suhu = sensorSuhu.getTempCByIndex(0);

  uint32_t n = 0;
  float mean = 0.0f, m2 = 0.0f;
  TickType_t last = xTaskGetTickCount();
  for (uint32_t i = 0; i < WINDOW_MS / SAMPLE_PERIOD_MS; i++) {
    vTaskDelayUntil(&last, pdMS_TO_TICKS(SAMPLE_PERIOD_MS));
    float x, y, z;

    if (motionSiap && bacaMotion(x, y, z)) {
        // Debug data mentah accelerometer
        Serial.printf("[RAW] X=%.2f mg | Y=%.2f mg | Z=%.2f mg\n", x, y, z);

        float mag = sqrtf(x * x + y * y + z * z);

        n++;
        float delta = mag - mean;
        mean += delta / n;
        m2 += delta * (mag - mean);
  }

  }

  SensorData d;
  if (n < 10) {
    d.activity = ACTIVITY_INVALID;
  } else {
    float scaled = sqrtf(m2 / (n - 1)) * ACTIVITY_PER_MG;
    if (scaled > 254.0f) scaled = 254.0f;
    d.activity = (uint8_t)scaled;
  }
  d.tempX100 = (suhu == DEVICE_DISCONNECTED_C) ? (int16_t)TEMP_INVALID
                                               : (int16_t)lroundf(suhu * 100.0f);
  d.ts = g_uptimeS + (millis() / 1000);

Serial.println("\n========== MOTION DEBUG ==========");
Serial.printf("[MOTION] Sensor siap : %s\n",
              motionSiap ? "YA" : "TIDAK");

Serial.printf("[MOTION] Sampel valid : %lu\n",
              (unsigned long)n);

Serial.printf("[MOTION] Minimum sampel : 10\n");

Serial.println("==================================");

    Serial.println("\n========== COW HEALTH MONITOR ==========");
    Serial.printf("[COLLAR] ID             : %d\n", COLLAR_ID);

    if (d.tempX100 != TEMP_INVALID) {
        Serial.printf("[TEMPERATURE]           : %.2f C\n",
                    d.tempX100 / 100.0f);
    } else {
        Serial.println("[TEMPERATURE]           : INVALID");
    }

    if (d.activity != ACTIVITY_INVALID) {
        Serial.printf("[MOTION] Activity Score : %u\n", d.activity);
    } else {
        Serial.println("[MOTION] Activity Score : INVALID");
    }

    Serial.printf("[TIMESTAMP]             : %lu s\n",
                (unsigned long)d.ts);
    Serial.println("========================================");

xQueueSend(g_dataQueue, &d, portMAX_DELAY);
  g_sensorDone = true;
  vTaskDelete(NULL);
}

// mesh 
static void kirimData(const SensorData &d) {
  JsonDocument doc;
  doc["type"] = "data";
  doc["id"]   = COLLAR_ID;
  doc["temp"] = d.tempX100;
  doc["act"]  = d.activity;
  doc["ts"]   = d.ts;
  String out;
  serializeJson(doc, out);
  mesh.sendBroadcast(out);
  Serial.println("[MESH] kirim: " + out);
}

static void onReceiveCb(uint32_t from, String &msg) {
  JsonDocument doc;
  if (deserializeJson(doc, msg)) return;
  const char *type = doc["type"] | "";
  int id = doc["id"] | -1;
  if (strcmp(type, "ack") != 0 || id != COLLAR_ID) return;

  uint32_t s = doc["sleep"] | 0;
  if (s > 0) {
    if (s < SLEEP_INTERVAL_MIN_S) s = SLEEP_INTERVAL_MIN_S;
    if (s > SLEEP_INTERVAL_MAX_S) s = SLEEP_INTERVAL_MAX_S;
    g_sleepIntervalS = (uint16_t)s;
  }
  Serial.printf("[MESH] ACK dari %lu, sleep=%u s\n", (unsigned long)from, (unsigned)g_sleepIntervalS);
  g_ackReceived = true;
}

// sleepmode
static void goToSleep(const char *alasan) {
  if (g_sensorDone) {
    tulisRegister(0x6B, 0x40);     
  }
  mesh.stop();

  uint16_t interval = g_sleepIntervalS;
  g_uptimeS += (millis() / 1000) + interval;
  Serial.printf("[SLEEP] %s, tidur %u s\n", alasan, (unsigned)interval);
  Serial.flush();

  esp_sleep_enable_timer_wakeup((uint64_t)interval * 1000000ULL);
  esp_deep_sleep_start();
}

// setup
void setup() {
  setCpuFrequencyMhz(80);          
  Serial.begin(115200);

  if (g_rtcMagic != RTC_MAGIC) {   
    g_rtcMagic = RTC_MAGIC;
    g_sleepIntervalS = SLEEP_INTERVAL_DEFAULT_S;
    g_uptimeS = 0;
  }
  Serial.printf("\n[BOOT] collar %u, interval %u s, uptime %lu s\n",
                (unsigned)COLLAR_ID, (unsigned)g_sleepIntervalS, (unsigned long)g_uptimeS);

  g_dataQueue = xQueueCreate(1, sizeof(SensorData));
  g_awakeTimer = xTimerCreate("awakeMax", pdMS_TO_TICKS(AWAKE_MAX_MS), pdFALSE, nullptr, awakeTimeoutCb);
  xTimerStart(g_awakeTimer, 0);

  xTaskCreate(sensorTask, "sensor", 4096, NULL, 2, NULL);   

  mesh.setDebugMsgTypes(ERROR | STARTUP);
  mesh.init(MESH_PREFIX, MESH_PASSWORD, &userScheduler, MESH_PORT, WIFI_AP_STA, MESH_CHANNEL);
  mesh.onReceive(&onReceiveCb);
  mesh.setContainsRoot(true);     
}

void loop() {
  mesh.update();

  static bool havePkt = false;
  static bool sentOnce = false;
  static uint32_t lastSend = 0;
  static uint32_t ackAt = 0;
  static SensorData pkt;

  if (!havePkt && xQueueReceive(g_dataQueue, &pkt, 0) == pdTRUE) {
    havePkt = true;
  }

  if (havePkt && !g_ackReceived && !mesh.getNodeList().empty()) {
    if (!sentOnce || (millis() - lastSend) >= RETRY_MS) {
      kirimData(pkt);
      sentOnce = true;
      lastSend = millis();
    }
  }

  if (g_ackReceived) {
    if (ackAt == 0) ackAt = millis();
    if (millis() - ackAt >= 200) goToSleep("ACK diterima");  
  } else if (g_awakeTimeout) {
    goToSleep("timeout menunggu Gateway");
  }
}

