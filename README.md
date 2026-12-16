# Ujian Praktik PTA – Jaringan Sensor Nirkabel

Jaringan **ESP-NOW + MQTT** dengan 3 ESP32-C3 per kelompok:

```
Node A ──┐
         ├── ESP-NOW ──> Gateway ── Wi-Fi + MQTT ──> Dashboard dosen
Node B ──┘
```

## Isi repository

| Folder / file | Untuk | Keterangan |
|---|---|---|
| `paket.h` | semua board | struct BEACON, DATA, ACK dan fungsi CRC-8 |
| `Gateway/` | pemegang Gateway | Wi-Fi, MQTT, BEACON, validasi DATA, ACK, publish JSON |
| `Node_A/`, `Node_B/` | pemegang Node | cari gateway, kirim DATA tiap 5 detik, tunggu ACK |

Setiap folder sudah berisi salinan `paket.h`. Buka file `.ino`-nya langsung dari folder masing-masing.

## Persiapan

1. Hotspot HP salah satu anggota: pita **2,4 GHz**, ada kuota.
2. Arduino IDE: board **esp32 by Espressif** (3.x), library **PubSubClient**.
3. Tools: **ESP32C3 Dev Module**, **USB CDC On Boot: Enabled**.

## Yang perlu diubah sebelum upload

| File | Ubah |
|---|---|
| `Gateway.ino` | `GRP`, `NIM`, `WIFI_SSID`, `WIFI_PASS` |
| `Node_A.ino` / `Node_B.ino` | `GRP`, `NIM` |

`GRP` (nomor kelompok) harus sama di ketiga board.

## Urutan menjalankan

1. Upload **Gateway** lebih dulu. Serial Monitor (115200) harus menampilkan `MQTT tersambung` dan nonce dari dosen.
2. Upload **Node A** dan **Node B**. Serial Monitor harus menampilkan `Gateway K… ditemukan`.
3. Pantau dashboard dosen.

## Topik MQTT

| Topik | Arah | Isi |
|---|---|---|
| `ptawsn/ug/k<N>/nonce` | dosen → gateway | hex 4 digit (retained) |
| `ptawsn/ug/k<N>/data` | gateway → dosen | JSON data node |
| `ptawsn/ug/k<N>/status` | gateway → dosen | online / offline |

## Tugas ujian

Tugas analisis, masalah, dan tugas tambahan diberikan oleh dosen saat ujian.
