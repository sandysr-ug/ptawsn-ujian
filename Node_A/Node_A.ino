// PTA - Jaringan Sensor Nirkabel | Ujian Pertemuan 3
// Board: ESP32C3 Dev Module, Arduino-ESP32 core 3.x, USB CDC On Boot = Enabled
// Letakkan paket.h di folder yang sama dengan file .ino ini.
#include "paket.h"
#include <WiFi.h>
#include <esp_now.h>
#include <esp_wifi.h>
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"

// ===== Ubah sesuai board Anda =====
#define GRP       1          // nomor kelompok
#define NODE_ID   'A'        // 'A' atau 'B'
#define NIM       50421007UL // NIM pemilik board ini
#define LED_PIN   8          // LED bawaan ESP32-C3 SuperMini (aktif LOW)
#define LED_ON    LOW
#define LED_OFF   HIGH

#define PERIOD_MS     5000   // kirim DATA tiap 5 detik
#define ACK_TIMEOUT   800    // tunggu ACK 800 ms
#define MAX_RETRY     3      // kirim ulang maksimal 3 kali
#define LOST_MS       10000  // 10 detik tanpa BEACON -> pindai ulang kanal

// ---------- antrean paket masuk: callback hanya menyalin ----------
typedef struct { uint8_t mac[6]; uint8_t len; uint8_t buf[32]; } RxItem;
QueueHandle_t rxq;
void onRecv(const esp_now_recv_info_t *info, const uint8_t *d, int len) {
  if (len <= 0 || len > 32) return;
  RxItem it;
  memcpy(it.mac, info->src_addr, 6);
  it.len = (uint8_t)len;
  memcpy(it.buf, d, len);
  xQueueSend(rxq, &it, 0);
}

uint8_t gwMac[6];
bool     gwKnown = false;
uint8_t  channel = 1;
uint16_t lastRound = 0, lastNonce = 0;
uint32_t lastBeaconMs = 0;

Data     pending;            // paket yang sedang menunggu ACK
bool     waiting = false;
uint8_t  tries = 0;
uint32_t sentMs = 0, lastPeriod = 0;
uint16_t seq = 0;

uint32_t ledOffAt = 0;       // LED non-blocking

String macStr(const uint8_t *m) {
  char s[18];
  snprintf(s, sizeof(s), "%02X:%02X:%02X:%02X:%02X:%02X", m[0], m[1], m[2], m[3], m[4], m[5]);
  return String(s);
}

void setChannel(uint8_t ch) {
  channel = ch;
  esp_wifi_set_channel(ch, WIFI_SECOND_CHAN_NONE);
}

// Pindai kanal 1..13 sampai mendengar BEACON kelompok sendiri
void scanForGateway() {
  gwKnown = false;
  waiting = false;
  if (esp_now_is_peer_exist(gwMac)) esp_now_del_peer(gwMac);
  Serial.println("Memindai kanal...");
  while (!gwKnown) {
    for (uint8_t ch = 1; ch <= 13 && !gwKnown; ch++) {
      setChannel(ch);
      uint32_t t0 = millis();
      while (millis() - t0 < 2500 && !gwKnown) {   // beacon tiap 2 s
        RxItem it;
        if (xQueueReceive(rxq, &it, pdMS_TO_TICKS(50)) != pdTRUE) continue;
        if (it.len != sizeof(Beacon)) continue;
        Beacon b; memcpy(&b, it.buf, sizeof b);
        if (b.type != T_BEACON || b.grp != GRP || !crcOk(b)) continue;
        memcpy(gwMac, it.mac, 6);
        gwKnown = true;
        lastRound = b.round; lastNonce = b.nonce; lastBeaconMs = millis();
      }
    }
  }
  esp_now_peer_info_t p = {};
  memcpy(p.peer_addr, gwMac, 6);
  p.channel = 0;             // 0 = kanal aktif saat ini
  p.encrypt = false;
  esp_now_add_peer(&p);
  Serial.printf("Gateway K%d ditemukan: %s, kanal %d\n", GRP, macStr(gwMac).c_str(), channel);
}

void sendPending() {
  esp_now_send(gwMac, (const uint8_t *)&pending, sizeof(pending));
  sentMs = millis();
  tries++;
}

void newData() {
  seq++;
  pending.type = T_DATA;
  pending.grp = GRP;
  pending.node = NODE_ID;
  pending.nim = NIM;
  pending.seq = seq;
  pending.round = lastRound;
  pending.token = lastNonce + (uint16_t)(NIM & 0xFFFF);
  pending.suhu_x100 = (int16_t)lroundf(temperatureRead() * 100.0f);
  setCrc(pending);
  tries = 0;
  waiting = true;
  sendPending();
  Serial.printf("DATA seq=%u round=%u token=%04X suhu=%.2f\n", seq, pending.round, pending.token, pending.suhu_x100 / 100.0);
}

const char *statusText(uint8_t s) {
  switch (s) {
    case 0: return "OK";
    case 1: return "CRC salah";
    case 2: return "token salah";
    case 3: return "round kedaluwarsa";
    case 5: return "gateway offline (MQTT putus)";
    default: return "tidak dikenal";
  }
}

void handle(const RxItem &it) {
  if (memcmp(it.mac, gwMac, 6) != 0) return;          // hanya dari gateway sendiri
  uint8_t type = it.buf[0];
  if (type == T_BEACON && it.len == sizeof(Beacon)) {
    Beacon b; memcpy(&b, it.buf, sizeof b);
    if (!crcOk(b) || b.grp != GRP) return;
    lastRound = b.round; lastNonce = b.nonce; lastBeaconMs = millis();
  } else if (type == T_ACK && it.len == sizeof(Ack)) {
    Ack a; memcpy(&a, it.buf, sizeof a);
    if (!crcOk(a) || a.grp != GRP || a.node != NODE_ID) return;
    if (!waiting || a.seq != pending.seq) return;      // ACK lama
    waiting = false;
    Serial.printf("ACK seq=%u: %s\n", a.seq, statusText(a.status));
    if (a.status == 0) { digitalWrite(LED_PIN, LED_ON); ledOffAt = millis() + 300; }
  }
}

void setup() {
  Serial.begin(115200);
  delay(500);
  pinMode(LED_PIN, OUTPUT);
  digitalWrite(LED_PIN, LED_OFF);
  WiFi.mode(WIFI_STA);
  WiFi.disconnect();
  Serial.printf("Node %c K%d, MAC %s, NIM %lu\n", NODE_ID, GRP, WiFi.macAddress().c_str(), (unsigned long)NIM);
  rxq = xQueueCreate(16, sizeof(RxItem));
  if (esp_now_init() != ESP_OK) { Serial.println("ESP-NOW gagal"); while (true) delay(1000); }
  esp_now_register_recv_cb(onRecv);
  scanForGateway();
}

void loop() {
  RxItem it;
  while (xQueueReceive(rxq, &it, 0) == pdTRUE) handle(it);

  uint32_t now = millis();
  if (now - lastBeaconMs > LOST_MS) { Serial.println("BEACON hilang"); scanForGateway(); return; }

  if (waiting && now - sentMs > ACK_TIMEOUT) {
    if (tries <= MAX_RETRY) { Serial.printf("ulang %u seq=%u\n", tries, pending.seq); sendPending(); }
    else { waiting = false; Serial.printf("GAGAL seq=%u\n", pending.seq); }
  }
  if (!waiting && now - lastPeriod >= PERIOD_MS) { lastPeriod = now; newData(); }

  if (ledOffAt && (int32_t)(now - ledOffAt) >= 0) { digitalWrite(LED_PIN, LED_OFF); ledOffAt = 0; }
}
