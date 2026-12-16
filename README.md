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

## Materi dan format laporan

Slide pertemuan 1–3, ringkasan ujian, dan format laporan (PDF dan DOCX) ada di Google Drive:

**[📁 Folder materi PTA WSN](https://drive.google.com/drive/folders/1WEUc74Ml3_3DBRjW70nq_mfm7QMIMnow)**

| File | Isi |
|---|---|
| `Pertemuan_1_IoT_dan_WSN.pdf` | Materi pertemuan 1 |
| `Pertemuan_2_UWSN_dan_Protokol_IoT.pdf` | Materi pertemuan 2 |
| `Pertemuan_3_ESP32_dan_Ujian_Live_Coding.pdf` | Materi pertemuan 3 dan ketentuan ujian |
| `Ringkasan_Ujian_PTA_WSN.pdf` | Ringkasan langkah ujian |
| `Laporan_Ujian_PTA_WSN.docx` / `.pdf` | Format laporan ujian |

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

Tugas ujian ada di slide pertemuan 3 (folder materi di atas).
