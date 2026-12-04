#pragma once

// ===== Mesh (sama persis di Collar dan Gateway) =====
#define MESH_PREFIX   "CowMonMesh"
#define MESH_PASSWORD "ecoherd2026"
#define MESH_PORT     5555
#define MESH_CHANNEL  6     // kalau Gateway terhubung ke router, samakan dengan channel router

// ===== Nilai khusus =====
#define TEMP_INVALID      (-32768)   // sensor suhu gagal
#define ACTIVITY_INVALID  255        // MPU6050 gagal

// ===== Interval sleep (detik) =====
#define SLEEP_INTERVAL_MIN_S      5
#define SLEEP_INTERVAL_MAX_S      3600
#define SLEEP_INTERVAL_DEFAULT_S  60

// ===== Format pesan (JSON) =====
// Collar -> Gateway (broadcast):
//   {"type":"data","id":1,"temp":3852,"act":42,"ts":3600}
//     temp = suhu x100 (3852 = 38,52 C), act = 0..254,
//     ts   = detik sejak Collar pertama menyala (bukan waktu nyata)
// Gateway -> Collar (sendSingle):
//   {"type":"ack","id":1,"sleep":60}
//     sleep = interval deep sleep berikutnya, detik
