// ESP32-S3 สั่งเปิด PC จากระยะไกลด้วย Wake-on-LAN ผ่าน MQTT + ping เช็กสถานะ เปิด/ปิด
// รายการเครื่องอยู่ใน devices.h รหัสผ่านอยู่ใน secrets.h
//
// Topic (<id> คือ id ของเครื่องใน devices.h เช่น pc1)
//   pcwol/<id>/cmd      แอปส่ง "wake" มาที่นี่ เพื่อสั่งเปิดเครื่อง
//   pcwol/<id>/state    "on" หรือ "off" จากการ ping (retained)
//   pcwol/<id>/log      ESP32 รายงานผลคำสั่ง
//   pcwol/devices       รายการเครื่องแบบ JSON ให้แอปใช้สร้างหน้าจอ (retained)
//   pcwol/esp32/status  "online" หรือ "offline" (retained)
//                       ถ้าเป็น offline ค่า state ของทุกเครื่องเชื่อถือไม่ได้

#include <Arduino.h>
#include <WiFi.h>
#include <WiFiMulti.h>
#include <WiFiUdp.h>
#include <WiFiClientSecure.h>
#include <PubSubClient.h>
#include "lwip/ip_addr.h"
#include "ping/ping_sock.h"
#include "secrets.h"
#include "devices.h"

const int BOOT_BUTTON = 0;              // กดแล้วส่ง magic packet ให้เครื่องแรกในรายการ
const uint16_t WOL_PORT = 9;
const uint32_t PING_ROUND_MS = 5000;    // ping ทุกเครื่องทุกๆ 5 วินาที
const int FAILS_BEFORE_OFF = 2;         // ping ไม่ตอบติดกันกี่รอบถึงถือว่าปิด

const char* TOPIC_STATUS  = "pcwol/esp32/status";
const char* TOPIC_DEVICES = "pcwol/devices";

WiFiMulti wifiMulti;
WiFiUDP udp;
WiFiClientSecure tlsClient;
PubSubClient mqtt(tlsClient);

// สถานะของแต่ละเครื่อง (task ping เป็นคนเขียน, loop() เป็นคนอ่านไป publish)
struct DeviceState {
  volatile bool known = false;     // ping ครบรอบแรกแล้วหรือยัง
  volatile bool on = false;
  volatile int fails = 0;
  volatile bool changed = false;   // ต้อง publish ใหม่ไหม
};
DeviceState states[DEVICE_COUNT];

// ---------- Wi-Fi ----------

// 15 หรือ 202 = รหัสผ่านผิด, 201 = หาชื่อ Wi-Fi ไม่เจอ
void onWiFiEvent(WiFiEvent_t event, WiFiEventInfo_t info) {
  if (event == ARDUINO_EVENT_WIFI_STA_DISCONNECTED) {
    Serial.printf("\nWi-Fi หลุด/ต่อไม่ได้ reason=%d\n", info.wifi_sta_disconnected.reason);
  }
}

// ต่อ Wi-Fi ที่เจอและสัญญาณแรงที่สุดจากรายการ WIFI_NETWORKS ใน secrets.h
void connectWiFi() {
  static bool ready = false;
  if (!ready) {
    WiFi.onEvent(onWiFiEvent);
    WiFi.mode(WIFI_STA);
    for (int i = 0; i < WIFI_COUNT; i++) {
      wifiMulti.addAP(WIFI_NETWORKS[i].ssid, WIFI_NETWORKS[i].pass);
    }
    ready = true;
  }
  Serial.printf("กำลังหา Wi-Fi ที่รู้จัก (%d เครือข่าย)", WIFI_COUNT);
  while (wifiMulti.run(10000) != WL_CONNECTED) {
    Serial.print(".");
    delay(1000);
  }
  Serial.println();
  Serial.printf("ต่อ Wi-Fi: %s  IP = %s\n", WiFi.SSID().c_str(), WiFi.localIP().toString().c_str());
}

// ---------- Wake-on-LAN ----------

// magic packet = FF x6 ตามด้วย MAC ซ้ำ 16 ครั้ง รวม 102 ไบต์
bool sendMagicPacket(const uint8_t mac[6]) {
  uint8_t packet[102];
  memset(packet, 0xFF, 6);
  for (int i = 0; i < 16; i++) {
    memcpy(packet + 6 + i * 6, mac, 6);
  }
  udp.beginPacket(WiFi.broadcastIP(), WOL_PORT);
  udp.write(packet, sizeof(packet));
  return udp.endPacket();
}

// ---------- Ping ----------

static SemaphoreHandle_t pingDone;
static volatile bool pingReplied;

static void onPingSuccess(esp_ping_handle_t, void*) { pingReplied = true; }
static void onPingEnd(esp_ping_handle_t, void*) { xSemaphoreGive(pingDone); }

// ping 2 ครั้ง ถ้าตอบครั้งใดครั้งหนึ่งถือว่าเปิดอยู่
bool pingHost(const char* ipStr) {
  ip_addr_t target;
  if (!ipaddr_aton(ipStr, &target)) return false;

  esp_ping_config_t cfg = ESP_PING_DEFAULT_CONFIG();
  cfg.target_addr = target;
  cfg.count = 2;
  cfg.interval_ms = 300;
  cfg.timeout_ms = 1000;

  esp_ping_callbacks_t cbs = {};
  cbs.on_ping_success = onPingSuccess;
  cbs.on_ping_end = onPingEnd;

  esp_ping_handle_t handle;
  pingReplied = false;
  if (esp_ping_new_session(&cfg, &cbs, &handle) != ESP_OK) return false;
  esp_ping_start(handle);
  xSemaphoreTake(pingDone, pdMS_TO_TICKS(5000));
  esp_ping_stop(handle);
  esp_ping_delete_session(handle);
  return pingReplied;
}

// ping แยกเป็นอีก task จะได้ไม่ทำให้การรับคำสั่ง MQTT ช้า
void pingTask(void*) {
  for (;;) {
    if (WiFi.status() == WL_CONNECTED) {
      for (int i = 0; i < DEVICE_COUNT; i++) {
        bool reply = pingHost(DEVICES[i].ip);
        DeviceState& s = states[i];
        bool wasOn = s.on, wasKnown = s.known;
        if (reply) {
          s.fails = 0;
          s.on = true;
        } else if (++s.fails >= FAILS_BEFORE_OFF) {
          s.on = false;
        }
        // รอบแรกถือว่ารู้สถานะเมื่อ ping ตอบ หรือไม่ตอบครบจำนวนรอบ
        if (reply || s.fails >= FAILS_BEFORE_OFF) s.known = true;
        if (s.known && (!wasKnown || s.on != wasOn)) s.changed = true;
      }
    }
    vTaskDelay(pdMS_TO_TICKS(PING_ROUND_MS));
  }
}

// ---------- MQTT ----------

String topicFor(const Device& d, const char* suffix) {
  return String("pcwol/") + d.id + "/" + suffix;
}

int findDevice(const String& id) {
  for (int i = 0; i < DEVICE_COUNT; i++) {
    if (id == DEVICES[i].id) return i;
  }
  return -1;
}

void handleCommand(int idx, const String& cmd) {
  const Device& d = DEVICES[idx];
  String logTopic = topicFor(d, "log");

  if (cmd == "wake") {
    bool ok = sendMagicPacket(d.mac);
    Serial.printf("[%s] ส่ง magic packet %s\n", d.id, ok ? "แล้ว" : "ไม่สำเร็จ");
    mqtt.publish(logTopic.c_str(), ok ? "magic packet sent" : "magic packet failed");
  } else {
    mqtt.publish(logTopic.c_str(), ("unknown command: " + cmd).c_str());
  }
}

// topic ที่เข้ามาจะเป็นรูป pcwol/<id>/cmd
void onMqttMessage(char* topic, byte* payload, unsigned int length) {
  String msg;
  for (unsigned int i = 0; i < length; i++) msg += (char)payload[i];
  msg.trim();
  String t(topic);
  Serial.printf("ได้รับ [%s]: %s\n", topic, msg.c_str());

  if (!t.startsWith("pcwol/") || !t.endsWith("/cmd")) return;
  String id = t.substring(6, t.length() - 4);
  int idx = findDevice(id);
  if (idx < 0) {
    Serial.printf("ไม่รู้จักเครื่อง id=%s\n", id.c_str());
    return;
  }
  handleCommand(idx, msg);
}

// JSON เช่น [{"id":"pc1","name":"PC ที่บ้าน"}]
String devicesJson() {
  String json = "[";
  for (int i = 0; i < DEVICE_COUNT; i++) {
    const Device& d = DEVICES[i];
    if (i) json += ",";
    json += "{\"id\":\"" + String(d.id) + "\",\"name\":\"" + String(d.name) + "\"}";
  }
  return json + "]";
}

void connectMqtt() {
  String clientId = String(MQTT_USER) + "-" + WiFi.macAddress();
  clientId.replace(":", "");

  while (!mqtt.connected()) {
    Serial.printf("กำลังต่อ MQTT: %s ... ", MQTT_HOST);
    bool ok = mqtt.connect(clientId.c_str(), MQTT_USER, MQTT_PASS,
                           TOPIC_STATUS, 1, true, "offline");
    if (ok) {
      Serial.println("สำเร็จ");
      mqtt.publish(TOPIC_STATUS, "online", true);
      mqtt.publish(TOPIC_DEVICES, devicesJson().c_str(), true);
      mqtt.subscribe("pcwol/+/cmd", 1);
      // ต่อใหม่แล้วส่งสถานะทุกเครื่องซ้ำ เผื่อระหว่างหลุดมีการเปลี่ยนแปลง
      for (int i = 0; i < DEVICE_COUNT; i++) {
        if (states[i].known) states[i].changed = true;
      }
      Serial.printf("ดูแล %d เครื่อง รอคำสั่งที่ pcwol/<id>/cmd\n", DEVICE_COUNT);
    } else {
      // -2 = ต่อเซิร์ฟเวอร์ไม่ได้/TLS ไม่ผ่าน, 4 = user/password ผิด, 5 = ไม่มีสิทธิ์
      Serial.printf("ไม่สำเร็จ (state=%d) ลองใหม่ใน 5 วินาที\n", mqtt.state());
      delay(5000);
    }
  }
}

void publishChangedStates() {
  for (int i = 0; i < DEVICE_COUNT; i++) {
    if (!states[i].changed) continue;
    states[i].changed = false;
    const char* value = states[i].on ? "on" : "off";
    mqtt.publish(topicFor(DEVICES[i], "state").c_str(), value, true);
    Serial.printf("[%s] สถานะ: %s\n", DEVICES[i].id, value);
  }
}

// ---------- main ----------

void setup() {
  Serial.begin(115200);
  delay(1500);
  pinMode(BOOT_BUTTON, INPUT_PULLUP);

  connectWiFi();

  pingDone = xSemaphoreCreateBinary();
  xTaskCreate(pingTask, "ping", 4096, nullptr, 1, nullptr);

  tlsClient.setCACert(MQTT_CA_CERT);
  mqtt.setServer(MQTT_HOST, MQTT_PORT);
  mqtt.setCallback(onMqttMessage);
  mqtt.setKeepAlive(60);
  mqtt.setBufferSize(1024);  // เผื่อรายการเครื่องยาว
  connectMqtt();
}

void loop() {
  if (WiFi.status() != WL_CONNECTED) {
    Serial.println("Wi-Fi หลุด กำลังต่อใหม่");
    connectWiFi();
  }
  if (!mqtt.connected()) {
    connectMqtt();
  }
  mqtt.loop();
  publishChangedStates();

  if (digitalRead(BOOT_BUTTON) == LOW) {
    handleCommand(0, "wake");
    delay(500);
    while (digitalRead(BOOT_BUTTON) == LOW) delay(10);
  }
  delay(10);
}
