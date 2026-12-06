#include <math.h>
#include "shared.h"

static Status_t current = ST_NORMAL;

#define ACT_HIST 5
static uint8_t actHist[ACT_HIST];
static uint8_t actCount = 0, actIdx = 0;

static bool activityLow(uint8_t act) {
  if (act == ACTIVITY_INVALID || actCount < 3) return false;
  float sum = 0;
  for (uint8_t i = 0; i < actCount; i++) sum += actHist[i];
  float avg = sum / actCount;
  return avg >= 10.0f && act < avg * 0.5f;    
}

static void pushActivity(uint8_t act) {
  if (act == ACTIVITY_INVALID) return;
  actHist[actIdx] = act;
  actIdx = (actIdx + 1) % ACT_HIST;
  if (actCount < ACT_HIST) actCount++;
}

static Status_t classify(float tempC, uint8_t act) {
  float warn, crit;
  xSemaphoreTake(cfgMutex, portMAX_DELAY);
  warn = cfg.thresh_warn;
  crit = cfg.thresh_crit;
  xSemaphoreGive(cfgMutex);

  bool low = activityLow(act);
  pushActivity(act);

  if (isnan(tempC)) return ST_WARNING;       
  if (tempC >= crit) return ST_CRITICAL;
  if (tempC >= warn) return ST_WARNING;
  if (low) return ST_WARNING;
  return ST_NORMAL;
}

//LED
static void updateOutputs(Status_t s) {
  uint32_t t = millis();
  digitalWrite(PIN_LED_GREEN,  s == ST_NORMAL);
  digitalWrite(PIN_LED_YELLOW, s == ST_WARNING);
  digitalWrite(PIN_LED_RED,    s == ST_CRITICAL || (s == ST_OFFLINE && (t % 1000) < 500));
}

static void publish(const GatewayData_t &d) {
  xQueueSend(qCloud, &d, 0);
}

// ISR tombol reset 
static volatile uint32_t lastBtnMs = 0;
static void IRAM_ATTR onResetButton() {
  uint32_t now = millis();
  if (now - lastBtnMs < 250) return;          ]
  lastBtnMs = now;
  BaseType_t hp = pdFALSE;
  xSemaphoreGiveFromISR(resetSem, &hp);
  if (hp) portYIELD_FROM_ISR();
}

static void alarmTask(void *) {
  CollarReading_t r;
  Event_t e;
  GatewayData_t last = {0, NAN, ACTIVITY_INVALID, ST_NORMAL};

  for (;;) {
    if (xQueueReceive(qReading, &r, pdMS_TO_TICKS(50))) {
      last.id   = r.id;
      last.temp = (r.temp_x100 == TEMP_INVALID) ? NAN : r.temp_x100 / 100.0f;
      last.act  = r.act;

      Status_t raw = classify(last.temp, r.act);
      if (raw != ST_NORMAL) {
        current = raw;
        autoResetStop();
      } else if (current == ST_WARNING || current == ST_CRITICAL) {
        autoResetStart();                     
      } else {
        current = ST_NORMAL;                   
        autoResetStop();
      }
      last.status = current;
      publish(last);
    }

    while (xQueueReceive(qEvent, &e, 0)) {
      if (e == EVT_OFFLINE) {
        current = ST_OFFLINE;
      } else if (e == EVT_AUTORESET) {
        if (current == ST_WARNING || current == ST_CRITICAL) current = ST_NORMAL;
      } else if (e == EVT_BTN_RESET) {
        current = ST_NORMAL;                  
        autoResetStop();
      }
      last.status = current;
      publish(last);
    }

    if (xSemaphoreTake(resetSem, 0)) {
      Event_t ev = EVT_BTN_RESET;
      xQueueSend(qEvent, &ev, 0);
    }

    updateOutputs(current);
  }
}

void alarmStart() {
  pinMode(PIN_LED_GREEN, OUTPUT);
  pinMode(PIN_LED_YELLOW, OUTPUT);
  pinMode(PIN_LED_RED, OUTPUT);
  pinMode(PIN_BTN_RESET, INPUT_PULLUP);
  attachInterrupt(digitalPinToInterrupt(PIN_BTN_RESET), onResetButton, FALLING);
  xTaskCreatePinnedToCore(alarmTask, "alarm", 4096, NULL, PRIO_ALARM, NULL, CORE_LOGIC);
}
