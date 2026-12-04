#pragma once
// Kontrak internal Gateway. Pemilik: Orang 2. Orang 3 dan 4 hanya menambah baris,
// jangan mengubah yang sudah ada tanpa kabar.
#include <Arduino.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include <freertos/queue.h>
#include <freertos/semphr.h>
#include <freertos/timers.h>
#include "protocol.h"

// ---------- Pin (TODO: sesuaikan dengan rangkaian) ----------
#define PIN_LED_GREEN   25
#define PIN_LED_YELLOW  26
#define PIN_LED_RED     27
#define PIN_BUZZER      14
#define PIN_BTN_RESET   13      // tombol ke GND (INPUT_PULLUP)
#define LCD_I2C_ADDR    0x27    // jika LCD kosong coba 0x3F

// ---------- Prioritas dan core ----------
#define PRIO_ALARM      3
#define PRIO_MESH       2
#define PRIO_CLOUD      2
#define PRIO_DISPLAY    1
#define CORE_RADIO      0   // mesh + cloud
#define CORE_LOGIC      1   // alarm + display

// ---------- Tipe data ----------
typedef enum { ST_NORMAL, ST_WARNING, ST_CRITICAL, ST_OFFLINE } Status_t;
typedef enum { EVT_OFFLINE, EVT_AUTORESET, EVT_BTN_RESET } Event_t;

// Hasil parsing pesan "data" dari Collar (mesh_node -> alarmTask)
typedef struct {
  uint8_t  id;
  int16_t  temp_x100;
  uint8_t  act;
  uint32_t ts;
} CollarReading_t;

// Hasil alarmTask, dikirim ke cloud dan display
typedef struct {
  uint8_t  id;
  float    temp;        // C, NAN jika sensor gagal
  uint8_t  act;         // ACTIVITY_INVALID jika sensor gagal
  Status_t status;
} GatewayData_t;

// Konfigurasi bersama (lindungi dengan cfgMutex)
typedef struct {
  float    thresh_warn;      // default 39.5
  float    thresh_crit;      // default 40.5
  uint32_t sleep_interval;   // detik, default SLEEP_INTERVAL_DEFAULT_S
} Config_t;

// ---------- Objek bersama (dibuat di main.cpp) ----------
extern QueueHandle_t     qReading;   // mesh_node   -> alarmTask   (CollarReading_t)
extern QueueHandle_t     qCloud;     // alarmTask   -> cloudTask   (GatewayData_t)
extern QueueHandle_t     qDisplay;   // alarmTask   -> displayTask (GatewayData_t)
extern QueueHandle_t     qEvent;     // timer/tombol-> alarmTask   (Event_t)
extern SemaphoreHandle_t cfgMutex;   // melindungi cfg
extern SemaphoreHandle_t lcdMutex;   // melindungi LCD
extern SemaphoreHandle_t resetSem;   // tombol reset alarm (fisik atau Blynk V5)
extern Config_t          cfg;

// ---------- Fungsi init tiap bagian (dipanggil dari main.cpp) ----------
void meshStart();     // Orang 2  (mesh_node.cpp)
void alarmStart();    // Orang 2  (alarm.cpp)
void cloudStart();    // Orang 3  (cloud.cpp)
void displayStart();  // Orang 4  (display_timers.cpp)

// ---------- Fungsi lintas bagian ----------
bool meshStationConnected();   // mesh_node.cpp : Gateway sudah dapat IP dari router
void offlineTimerKick();       // display_timers.cpp : ada paket baru, reset timer OFFLINE
void autoResetStart();         // display_timers.cpp : mulai hitung mundur auto-reset (jika belum jalan)
void autoResetStop();          // display_timers.cpp : batalkan hitung mundur
