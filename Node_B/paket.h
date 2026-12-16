// paket.h - format paket ujian PTA WSN (sama untuk Gateway, Node A, Node B)
// Cara pakai: salin file ini ke folder sketch, lalu tulis  #include "paket.h"
#pragma once
#include <Arduino.h>

// ===== Spesifikasi paket ujian (identik di semua board) =====
#define T_BEACON 0xB1
#define T_DATA   0xD2
#define T_ACK    0xA3
#define T_CMD    0xC4   // instruksi tambahan

typedef struct __attribute__((packed)) {
  uint8_t  type;      // 0xB1
  uint8_t  grp;       // nomor kelompok 1..3
  uint16_t round;     // naik 1 tiap beacon
  uint16_t nonce;     // dari dosen lewat MQTT
  uint8_t  crc;       // CRC-8 byte 0..5
} Beacon;             // 7 byte

typedef struct __attribute__((packed)) {
  uint8_t  type;      // 0xD2
  uint8_t  grp;
  uint8_t  node;      // 'A' atau 'B'
  uint32_t nim;       // NIM pemilik board
  uint16_t seq;       // mulai 1; sama saat kirim ulang
  uint16_t round;     // round beacon terakhir
  uint16_t token;     // nonce XOR (nim & 0xFFFF)
  int16_t  suhu_x100; // temperatureRead() x 100
  uint8_t  crc;       // CRC-8 byte 0..14
} Data;               // 16 byte

typedef struct __attribute__((packed)) {
  uint8_t  type;      // 0xA3
  uint8_t  grp;
  uint8_t  node;
  uint16_t seq;       // seq yang di-ACK
  uint8_t  status;    // 0 OK,1 CRC,2 token,3 round,5 gateway offline
  uint8_t  crc;       // CRC-8 byte 0..5
} Ack;                // 7 byte

typedef struct __attribute__((packed)) {
  uint8_t  type;      // 0xC4
  uint8_t  grp;
  uint8_t  node;      // 'A' atau 'B'
  uint8_t  crc;       // CRC-8 byte 0..2
} Cmd;                // 4 byte

uint8_t crc8(const uint8_t *d, size_t n) {   // polinom 0x07, awal 0x00
  uint8_t c = 0x00;
  for (size_t i = 0; i < n; i++) {
    c ^= d[i];
    for (int b = 0; b < 8; b++) c = (c & 0x80) ? (uint8_t)((c << 1) ^ 0x07) : (uint8_t)(c << 1);
  }
  return c;
}
template <typename T> void setCrc(T &p) { p.crc = crc8((const uint8_t *)&p, sizeof(T) - 1); }
template <typename T> bool crcOk(const T &p) { return p.crc == crc8((const uint8_t *)&p, sizeof(T) - 1); }
