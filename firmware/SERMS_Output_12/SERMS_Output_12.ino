#include <WiFi.h>
#include <PubSubClient.h>
#include <ArduinoJson.h>

// ==================== WiFi ====================
#define WIFI_STA_NAME "YOUR_WIFI_SSID"      // ใส่ชื่อ WiFi ของคุณ
#define WIFI_STA_PASS "YOUR_WIFI_PASSWORD"  // อย่า commit รหัสจริงขึ้น GitHub

// ==================== MQTT ====================
#define MQTT_SERVER   "119.59.99.155"
#define MQTT_PORT     8883
#define MQTT_USERNAME ""
#define MQTT_PASSWORD ""
#define MQTT_NAME     "B6627225Thing"

#define RED1    18
#define GREEN1  19
#define RED2    23
#define GREEN2  22
#define BUZZER  14

#define LED_ON  LOW
#define LED_OFF HIGH

WiFiClient wifiClient;
PubSubClient mqtt(wifiClient);

enum Mode { NORMAL, ALARM, MUTE };
Mode bed1Mode = NORMAL;
Mode bed2Mode = NORMAL;

unsigned long lastBlink = 0;
bool blinkState = false;

bool buzzerState = false;
unsigned long lastBeep = 0;

StaticJsonDocument<256> doc;

void connectWiFi() {
  WiFi.mode(WIFI_STA);
  WiFi.begin(WIFI_STA_NAME, WIFI_STA_PASS);

  Serial.print("WiFi connecting");
  while (WiFi.status() != WL_CONNECTED) {
    delay(500);
    Serial.print(".");
  }
  Serial.println(" connected");
  Serial.print("IP: ");
  Serial.println(WiFi.localIP());
}

void mqttCallback(char* topic, byte* payload, unsigned int length) {

  String msg;
  for (uint32_t i = 0; i < length; i++) {
    msg += (char)payload[i];
  }
  msg.trim();

  const char* mode = nullptr;

  if (msg.startsWith("{")) {
    DeserializationError err = deserializeJson(doc, msg);
    if (err) return;
    mode = doc["mode"];
  } else {
    mode = msg.c_str();
  }

  if (!mode) return;

  if (strcmp(topic, "hospital/er/bed/B01/control") == 0) {
    if (!strcmp(mode, "normal")) bed1Mode = NORMAL;
    else if (!strcmp(mode, "alarm")) bed1Mode = ALARM;
    else if (!strcmp(mode, "mute") || !strcmp(mode, "monitor")) bed1Mode = MUTE;
  }

  if (strcmp(topic, "hospital/er/bed/B02/control") == 0) {
    if (!strcmp(mode, "normal")) bed2Mode = NORMAL;
    else if (!strcmp(mode, "alarm")) bed2Mode = ALARM;
    else if (!strcmp(mode, "mute") || !strcmp(mode, "monitor")) bed2Mode = MUTE;
  }

  Serial.printf("CMD %s → %s\n", topic, mode);
}

void connectMQTT() {
  while (!mqtt.connected()) {
    Serial.print("MQTT connecting...");
    if (mqtt.connect(MQTT_NAME, MQTT_USERNAME, MQTT_PASSWORD)) {
      Serial.println(" connected");
      mqtt.subscribe("hospital/er/bed/B01/control");
      mqtt.subscribe("hospital/er/bed/B02/control");
    } else {
      Serial.print(" failed, rc=");
      Serial.println(mqtt.state());
      delay(2000);
    }
  }
}

void setup() {
  Serial.begin(115200);

  pinMode(RED1, OUTPUT);
  pinMode(GREEN1, OUTPUT);
  pinMode(RED2, OUTPUT);
  pinMode(GREEN2, OUTPUT);
  pinMode(BUZZER, OUTPUT);

  digitalWrite(RED1, LED_OFF);
  digitalWrite(GREEN1, LED_OFF);
  digitalWrite(RED2, LED_OFF);
  digitalWrite(GREEN2, LED_OFF);
  digitalWrite(BUZZER, LOW);

  connectWiFi();

  mqtt.setServer(MQTT_SERVER, MQTT_PORT);
  mqtt.setCallback(mqttCallback);
  connectMQTT();
}

void loop() {
  if (!mqtt.connected()) connectMQTT();
  mqtt.loop();

  unsigned long now = millis();

  if (now - lastBlink >= 500) {
    lastBlink = now;
    blinkState = !blinkState;
  }

  if (bed1Mode == NORMAL) {
    digitalWrite(GREEN1, LED_ON);
    digitalWrite(RED1, LED_OFF);
  }
  else if (bed1Mode == ALARM) {
    digitalWrite(GREEN1, LED_OFF);
    digitalWrite(RED1, blinkState ? LED_ON : LED_OFF);
  }
  else { 
    digitalWrite(GREEN1, LED_OFF);
    digitalWrite(RED1, LED_ON);
  }

  if (bed2Mode == NORMAL) {
    digitalWrite(GREEN2, LED_ON);
    digitalWrite(RED2, LED_OFF);
  }
  else if (bed2Mode == ALARM) {
    digitalWrite(GREEN2, LED_OFF);
    digitalWrite(RED2, blinkState ? LED_ON : LED_OFF);
  }
  else { 
    digitalWrite(GREEN2, LED_OFF);
    digitalWrite(RED2, LED_ON);
  }

  bool anyAlarm =
    (bed1Mode == ALARM) ||
    (bed2Mode == ALARM);

  if (anyAlarm) {
    if (now - lastBeep >= 1000) {   
      lastBeep = now;
      buzzerState = !buzzerState;
      digitalWrite(BUZZER, buzzerState ? HIGH : LOW);
    }
  } else {
    digitalWrite(BUZZER, LOW);
    buzzerState = false;
  }
}
