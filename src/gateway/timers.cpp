#include "shared.h"

static constexpr uint32_t OFFLINE_GRACE_MS = 30000;
static constexpr uint32_t AUTO_RESET_MS = 30000;
static TimerHandle_t offlineTimer;
static TimerHandle_t autoResetTimer;

static void onOffline(TimerHandle_t) {
  Event_t event = EVT_OFFLINE;
  xQueueSend(qEvent, &event, 0);
}

static void onAutoReset(TimerHandle_t) {
  Event_t event = EVT_AUTORESET;
  xQueueSend(qEvent, &event, 0);
}

void timersStart() {
  offlineTimer = xTimerCreate("offline", pdMS_TO_TICKS(OFFLINE_GRACE_MS),
                              pdFALSE, nullptr, onOffline);
  autoResetTimer = xTimerCreate("autoReset", pdMS_TO_TICKS(AUTO_RESET_MS),
                                pdFALSE, nullptr, onAutoReset);
}

void offlineTimerKick(uint32_t sleepSeconds) {
  // Beri tambahan waktu untuk boot, pengukuran, dan koneksi mesh collar.
  if (offlineTimer) {
    const uint32_t timeoutMs = sleepSeconds * 1000 + OFFLINE_GRACE_MS;
    xTimerChangePeriod(offlineTimer, pdMS_TO_TICKS(timeoutMs), pdMS_TO_TICKS(10));
  }
}

void autoResetStart() {
  // Bacaan normal berikutnya tidak mengulang hitung mundur yang masih aktif.
  if (autoResetTimer && xTimerIsTimerActive(autoResetTimer) == pdFALSE) {
    xTimerStart(autoResetTimer, pdMS_TO_TICKS(10));
  }
}

void autoResetStop() {
  if (autoResetTimer && xTimerIsTimerActive(autoResetTimer) != pdFALSE) {
    xTimerStop(autoResetTimer, pdMS_TO_TICKS(10));
  }
}
