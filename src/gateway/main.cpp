/*
 * main.cpp (Gateway)
 * Fungsi : membuat queue, mutex, dan semaphore, lalu menjalankan
 *          fungsi start setiap modul. Logika utama berada di task masing-masing.
 */
#include "shared.h"

QueueHandle_t     qReading;
QueueHandle_t     qCloud;
QueueHandle_t     qDisplay;
QueueHandle_t     qEvent;
SemaphoreHandle_t cfgMutex;
SemaphoreHandle_t lcdMutex;
SemaphoreHandle_t resetSem;

/* Nilai awal pengaturan; dapat diubah dari Node-RED lewat MQTT. */
Config_t cfg = {
  .thresh_warn    = 39.5f,
  .thresh_crit    = 40.5f,
  .sleep_interval = SLEEP_INTERVAL_DEFAULT_S,
};

void setup() {
  Serial.begin(115200);

  /* (1) Objek komunikasi antar-task dibuat lebih dulu. */
  qReading = xQueueCreate(8, sizeof(CollarReading_t));
  qCloud   = xQueueCreate(8, sizeof(GatewayData_t));
  qDisplay = xQueueCreate(4, sizeof(GatewayData_t));
  qEvent   = xQueueCreate(8, sizeof(Event_t));
  cfgMutex = xSemaphoreCreateMutex();
  lcdMutex = xSemaphoreCreateMutex();
  resetSem = xSemaphoreCreateBinary();

  /* (2) Setelah itu setiap modul dijalankan. */
  alarmStart();     /* alarm.cpp */
  meshStart();      /* mesh_node.cpp */
  cloudStart();     /* cloud.cpp */
  displayStart();   /* display_timers.cpp */
}

void loop() {
  vTaskDelete(NULL);   /* loop() tidak dipakai, seluruh proses berjalan di task */
}
