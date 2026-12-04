#pragma once
/*
 * shared.h
 * Bagian   : Orang 2
 * Isi      : definisi pin, prioritas task, tipe data, dan handle FreeRTOS
 *            yang dipakai bersama oleh seluruh file gateway.
 * Catatan  : bagian lain boleh menambah deklarasi baru, tetapi deklarasi
 *            yang sudah ada sebaiknya tidak diubah tanpa koordinasi.
 */
#include <Arduino.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include <freertos/queue.h>
#include <freertos/semphr.h>
#include <freertos/timers.h>
#include "protocol.h"

/* --- Pin perangkat (sesuaikan bila rangkaian berubah) --- */
#define PIN_LED_GREEN   25
#define PIN_LED_YELLOW  26
#define PIN_LED_RED     27
#define PIN_BUZZER      14
#define PIN_BTN_RESET   13      /* tombol ke GND, mode INPUT_PULLUP */
#define LCD_I2C_ADDR    0x27    /* beberapa modul LCD memakai 0x3F */

/* --- Prioritas task dan pembagian core --- */
#define PRIO_ALARM      3
#define PRIO_MESH       2
#define PRIO_CLOUD      2
#define PRIO_DISPLAY    1
#define CORE_RADIO      0   /* task yang memakai radio: mesh dan cloud */
#define CORE_LOGIC      1   /* task logika: alarm dan display */

/* --- Tipe data --- */
typedef enum { ST_NORMAL, ST_WARNING, ST_CRITICAL, ST_OFFLINE } Status_t;
typedef enum { EVT_OFFLINE, EVT_AUTORESET, EVT_BTN_RESET } Event_t;

/* Data mentah dari Collar setelah JSON diurai (mesh_node -> alarmTask). */
typedef struct {
  uint8_t  id;
  int16_t  temp_x100;
  uint8_t  act;
  uint32_t ts;
} CollarReading_t;

/* Data yang sudah diberi status oleh alarmTask, untuk cloud dan LCD. */
typedef struct {
  uint8_t  id;
  float    temp;        /* derajat Celcius, NAN bila sensor gagal */
  uint8_t  act;         /* bernilai ACTIVITY_INVALID bila sensor gagal */
  Status_t status;
} GatewayData_t;

/* Pengaturan yang bisa diubah saat berjalan. Akses wajib lewat cfgMutex. */
typedef struct {
  float    thresh_warn;      /* awal 39.5 */
  float    thresh_crit;      /* awal 40.5 */
  uint32_t sleep_interval;   /* satuan detik */
} Config_t;

/* --- Handle bersama (instansiasi ada di main.cpp) --- */
extern QueueHandle_t     qReading;   /* mesh_node    -> alarmTask   : CollarReading_t */
extern QueueHandle_t     qCloud;     /* alarmTask    -> cloudTask   : GatewayData_t   */
extern QueueHandle_t     qDisplay;   /* alarmTask    -> displayTask : GatewayData_t   */
extern QueueHandle_t     qEvent;     /* timer/tombol -> alarmTask   : Event_t         */
extern SemaphoreHandle_t cfgMutex;   /* penjaga variabel cfg */
extern SemaphoreHandle_t lcdMutex;   /* penjaga akses LCD */
extern SemaphoreHandle_t resetSem;   /* sinyal dari tombol reset fisik */
extern Config_t          cfg;

/* --- Fungsi start tiap modul, dipanggil berurutan di setup() --- */
void meshStart();     /* mesh_node.cpp      (Orang 2) */
void alarmStart();    /* alarm.cpp          (Orang 2) */
void cloudStart();    /* cloud.cpp          (Orang 3) */
void displayStart();  /* display_timers.cpp (Orang 4) */

/* --- Fungsi yang dipanggil lintas file --- */
bool meshStationConnected();   /* mesh_node.cpp: bernilai true bila gateway sudah memperoleh IP router */
void offlineTimerKick();       /* display_timers.cpp: paket masuk, timer OFFLINE diulang */
void autoResetStart();         /* display_timers.cpp: mulai hitung mundur auto-reset */
void autoResetStop();          /* display_timers.cpp: hentikan hitung mundur auto-reset */
