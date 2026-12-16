// PTA - Jaringan Sensor Nirkabel | Ujian Pertemuan 3
// Board: ESP32C3 Dev Module, Arduino-ESP32 core 3.x, USB CDC On Boot = Enabled
// Letakkan paket.h di folder yang sama dengan file .ino ini.
// Library: PubSubClient (Nick O'Leary)
#include "paket.h"
#include <WiFi.h>
#include <PubSubClient.h>
#include <esp_now.h>
#include <esp_random.h>
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"

// ===== Ubah sesuai kelompok =====
#define GRP        1
#define NIM        50421001UL            // NIM pemegang gateway
const char *WIFI_SSID = "PTA-WSN";       // hotspot dosen (2,4 GHz)
const char *WIFI_PASS = "12345678";
const char *MQTT_HOST = "broker.emqx.io";
const uint16_t MQTT_PORT = 1883;

#define BEACON_MS 2000

char T_STATUS[40], T_DATA_[40], T_NONCE[40];  // topik MQTT, dibuat dari GRP

WiFiClient net;
PubSubClient mqtt(net);

typedef struct { uint8_t mac[6]; uint8_t len; uint8_t buf[32]; int8_t rssi; } RxItem;
QueueHandle_t rxq;
void onRecv(const esp_now_recv_info_t *info, const uint8_t *d, int len) {
  if (len <= 0 || len > 32) return;
  RxItem it;
  memcpy(it.mac, info->src_addr, 6);
  it.len = (uint8_t)len;
  memcpy(it.buf, d, len);
  it.rssi = info->rx_ctrl ? info->rx_ctrl->rssi : 0;
  xQueueSend(rxq, &it, 0);
}

const uint8_t BCAST[6] = {0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF};
bool     haveNonce = false;
uint16_t nonce = 0, roundNo = 0;
uint32_t lastBeacon = 0, lastMqttTry = 0;
uint16_t lastSeq[2] = {0, 0};            // untuk node A dan B
uint8_t  nodeMac[2][6];               // MAC node A dan B (dipelajari dari DATA)
bool     nodeKnown[2] = {false, false};


void ensurePeer(const uint8_t *mac) {
  if (esp_now_is_peer_exist(mac)) return;
  esp_now_peer_info_t p = {};
  memcpy(p.peer_addr, mac, 6);
  p.channel = 0;
  p.encrypt = false;
  esp_now_add_peer(&p);
}

void onMqtt(char *topic, byte *payload, unsigned int len) {
  String t(topic), msg;
  for (unsigned int i = 0; i < len; i++) msg += (char)payload[i];
  msg.trim();
  if (t.endsWith("/nonce")) {
    if (msg.length() == 0) {                            // pesan kosong = nonce dihapus dosen
      haveNonce = false;
      Serial.println("Nonce dihapus dosen; BEACON berhenti");
      return;
    }
    nonce = (uint16_t)strtoul(msg.c_str(), nullptr, 16);
    haveNonce = true;
    Serial.printf("Nonce baru dari dosen: %04X\n", nonce);
  }
}

void mqttReconnect() {                                  // tidak memblokir ESP-NOW lama
  if (WiFi.status() != WL_CONNECTED || mqtt.connected()) return;
  if (millis() - lastMqttTry < 3000) return;
  lastMqttTry = millis();
  String id = "ptawsn-k" + String(GRP) + "-gw-" + String((uint32_t)esp_random(), HEX);
  if (mqtt.connect(id.c_str(), T_STATUS, 1, true, "offline")) {
    char s[64];
    snprintf(s, sizeof(s), "online nim=%lu ch=%d", (unsigned long)NIM, WiFi.channel());
    mqtt.publish(T_STATUS, s, true);
    mqtt.subscribe(T_NONCE);
    Serial.println("MQTT tersambung");
  }
}

void sendBeacon() {
  roundNo++;
  Beacon b = {T_BEACON, GRP, roundNo, nonce, 0};
  setCrc(b);
  esp_err_t r = esp_now_send(BCAST, (const uint8_t *)&b, sizeof b);
  Serial.printf("BEACON round=%u nonce=%04X kanal=%d %s\n",
                roundNo, nonce, WiFi.channel(), r == ESP_OK ? "terkirim" : "GAGAL");
}

void sendAck(const uint8_t *mac, const Data &d, uint8_t status) {
  Ack a = {T_ACK, GRP, d.node, d.seq, status, 0};
  setCrc(a);
  ensurePeer(mac);
  esp_now_send(mac, (const uint8_t *)&a, sizeof a);
}

void publishData(const Data &d, int8_t rssi, const char *status) {
  char js[220];
  snprintf(js, sizeof js,
    "{\"grp\":%u,\"node\":\"%c\",\"nim\":%lu,\"seq\":%u,\"round\":%u,\"nonce\":\"%04X\",\"token\":\"%04X\",\"suhu\":%.2f,\"rssi\":%d,\"status\":\"%s\"}",
    d.grp, d.node, (unsigned long)d.nim, d.seq, d.round, nonce, d.token, d.suhu_x100 / 100.0, rssi, status);
  mqtt.publish(T_DATA_, js);
  Serial.println(js);
}

void handle(const RxItem &it) {
  if (it.buf[0] != T_DATA || it.len != sizeof(Data)) return;
  Data d; memcpy(&d, it.buf, sizeof d);
  if (d.grp != GRP || (d.node != 'A' && d.node != 'B')) return;   // kelompok lain: abaikan
  int k = d.node - 'A';
  memcpy(nodeMac[k], it.mac, 6); nodeKnown[k] = true;

  if (!crcOk(d))                                         { sendAck(it.mac, d, 1); publishData(d, it.rssi, "CRC"); return; }
  if (d.token != (uint16_t)(nonce ^ (d.nim & 0xFFFF)))   { sendAck(it.mac, d, 2); publishData(d, it.rssi, "TOKEN"); return; }
  if (d.round != roundNo && d.round != (uint16_t)(roundNo - 1)) { sendAck(it.mac, d, 3); publishData(d, it.rssi, "ROUND"); return; }
  if (!mqtt.connected())                                 { sendAck(it.mac, d, 5); return; }
  if (d.seq == lastSeq[k]) { sendAck(it.mac, d, 0); return; }   // duplikat kirim ulang: ACK lagi, tidak di-publish
  lastSeq[k] = d.seq;
  sendAck(it.mac, d, 0);
  publishData(d, it.rssi, "OK");
}

void setup() {
  Serial.begin(115200);
  delay(500);
  snprintf(T_STATUS, 40, "ptawsn/ug/k%d/status", GRP);   // topik per kelompok
  snprintf(T_DATA_, 40, "ptawsn/ug/k%d/data", GRP);
  snprintf(T_NONCE, 40, "ptawsn/ug/k%d/nonce", GRP);
  WiFi.mode(WIFI_STA);
  WiFi.setSleep(false);                  // penting: power save membuat paket ESP-NOW hilang
  WiFi.setAutoReconnect(true);
  WiFi.begin(WIFI_SSID, WIFI_PASS);
  Serial.print("Wi-Fi");
  while (WiFi.status() != WL_CONNECTED) { delay(300); Serial.print("."); }
  Serial.printf("\nGateway K%d, MAC %s, kanal %d\n", GRP, WiFi.macAddress().c_str(), WiFi.channel());

  rxq = xQueueCreate(16, sizeof(RxItem));
  if (esp_now_init() != ESP_OK) { Serial.println("ESP-NOW gagal"); while (true) delay(1000); }
  esp_now_register_recv_cb(onRecv);
  ensurePeer(BCAST);

  mqtt.setServer(MQTT_HOST, MQTT_PORT);
  mqtt.setCallback(onMqtt);
  mqtt.setBufferSize(512);
  mqtt.setSocketTimeout(3);
}

void loop() {
  mqttReconnect();
  mqtt.loop();

  static uint32_t lastStatus = 0;                       // ulangi status online tiap 30 s
  if (mqtt.connected() && millis() - lastStatus > 30000) {
    lastStatus = millis();
    char s[64];
    snprintf(s, sizeof(s), "online nim=%lu ch=%d", (unsigned long)NIM, WiFi.channel());
    mqtt.publish(T_STATUS, s, true);
  }

  RxItem it;
  while (xQueueReceive(rxq, &it, 0) == pdTRUE) handle(it);

  if (haveNonce && millis() - lastBeacon >= BEACON_MS) { lastBeacon = millis(); sendBeacon(); }
  if (!haveNonce && millis() - lastBeacon >= 5000) { lastBeacon = millis(); Serial.println("Menunggu nonce dari dosen..."); }
}
