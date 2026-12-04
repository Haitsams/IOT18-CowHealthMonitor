// Gateway: koordinator. Pemilik: Orang 2.
// Hanya membuat objek bersama dan memanggil init tiap bagian.
// Orang 3 dan 4: cukup pastikan fungsi init Anda dipanggil di bawah.
#include "shared.h"

QueueHandle_t     qReading;
QueueHandle_t     qCloud;
QueueHandle_t     qDisplay;
QueueHandle_t     qEvent;
SemaphoreHandle_t cfgMutex;
SemaphoreHandle_t lcdMutex;
SemaphoreHandle_t resetSem;

Config_t cfg = {
  .thresh_warn    = 39.5f,
  .thresh_crit    = 40.5f,
  .sleep_interval = SLEEP_INTERVAL_DEFAULT_S,
};

void setup() {
  Serial.begin(115200);

  qReading = xQueueCreate(8, sizeof(CollarReading_t));
  qCloud   = xQueueCreate(8, sizeof(GatewayData_t));
  qDisplay = xQueueCreate(4, sizeof(GatewayData_t));
  qEvent   = xQueueCreate(8, sizeof(Event_t));
  cfgMutex = xSemaphoreCreateMutex();
  lcdMutex = xSemaphoreCreateMutex();
  resetSem = xSemaphoreCreateBinary();

  alarmStart();     // Orang 2
  meshStart();      // Orang 2
  cloudStart();     // Orang 3
  displayStart();   // Orang 4
}

void loop() {
  vTaskDelete(NULL);   // semua kerja ada di task
}
