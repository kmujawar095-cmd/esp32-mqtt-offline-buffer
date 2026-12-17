/*
  ESP32 Wi-Fi / MQTT telemetry with offline buffering
  - Samples an analog sensor every 5 seconds
  - Appends every reading to LittleFS before attempting transmission
  - Reconnects to Wi-Fi and MQTT on a timed retry schedule
  - Publishes buffered readings in order and removes them only after publish()
    reports success
  - No delay() calls; scheduling uses millis()

  Board: ESP32 Dev Module
  Example sensor: potentiometer or analog sensor on GPIO 34
  MQTT broker: test.mosquitto.org (public test broker; use your own broker
  for private/reliable deployments)
*/

#include <WiFi.h>
#include <PubSubClient.h>
#include <LittleFS.h>

const char* WIFI_SSID = "YOUR_WIFI_NAME";
const char* WIFI_PASSWORD = "YOUR_WIFI_PASSWORD";

const char* MQTT_HOST = "test.mosquitto.org";
const uint16_t MQTT_PORT = 1883;
const char* MQTT_TOPIC = "upstartinterns/YOUR_DEVICE_ID/readings";

const int SENSOR_PIN = 34;
const unsigned long SAMPLE_INTERVAL_MS = 5000;
const unsigned long WIFI_RETRY_INTERVAL_MS = 10000;
const unsigned long MQTT_RETRY_INTERVAL_MS = 5000;
const char* QUEUE_FILE = "/readings.txt";

WiFiClient wifiClient;
PubSubClient mqtt(wifiClient);

unsigned long lastSampleAt = 0;
unsigned long lastWiFiAttemptAt = 0;
unsigned long lastMqttAttemptAt = 0;
unsigned long sequenceNumber = 0;

bool filesystemReady = false;

String makeReading() {
  int raw = analogRead(SENSOR_PIN);
  unsigned long uptime = millis();

  String record = "{";
  record += "\"device\":\"esp32-demo\",";
  record += "\"seq\":" + String(sequenceNumber++) + ",";
  record += "\"uptime_ms\":" + String(uptime) + ",";
  record += "\"analog_raw\":" + String(raw);
  record += "}";

  return record;
}

bool appendToQueue(const String& record) {
  if (!filesystemReady) return false;

  File file = LittleFS.open(QUEUE_FILE, FILE_APPEND);
  if (!file) {
    Serial.println("ERROR: Could not open queue for append.");
    return false;
  }

  size_t written = file.println(record);
  file.close();

  if (written == 0) {
    Serial.println("ERROR: Queue write failed.");
    return false;
  }

  Serial.println("Buffered: " + record);
  return true;
}

// Publishes the oldest queued record. The queue file is rewritten only
// after the broker client reports a successful publish.
void publishQueuedReadings() {
  if (!filesystemReady || !mqtt.connected()) return;
  if (!LittleFS.exists(QUEUE_FILE)) return;

  File input = LittleFS.open(QUEUE_FILE, FILE_READ);
  if (!input) return;

  String firstRecord = input.readStringUntil('\n');
  String remaining = input.readString();
  input.close();

  firstRecord.trim();
  if (firstRecord.length() == 0) {
    LittleFS.remove(QUEUE_FILE);
    return;
  }

  if (mqtt.publish(MQTT_TOPIC, firstRecord.c_str())) {
    File output = LittleFS.open(QUEUE_FILE, FILE_WRITE);
    if (!output) {
      Serial.println("ERROR: Published, but queue could not be updated.");
      return;
    }

    if (remaining.length() > 0) output.print(remaining);
    output.close();

    Serial.println("Published: " + firstRecord);
  } else {
    Serial.println("Publish failed; record retained for retry.");
  }
}

void startWiFiIfNeeded() {
  unsigned long now = millis();

  if (WiFi.status() == WL_CONNECTED) return;
  if (now - lastWiFiAttemptAt < WIFI_RETRY_INTERVAL_MS) return;

  lastWiFiAttemptAt = now;
  Serial.println("Starting/retrying Wi-Fi connection...");
  WiFi.mode(WIFI_STA);
  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
}

void connectMqttIfNeeded() {
  unsigned long now = millis();

  if (WiFi.status() != WL_CONNECTED || mqtt.connected()) return;
  if (now - lastMqttAttemptAt < MQTT_RETRY_INTERVAL_MS) return;

  lastMqttAttemptAt = now;
  String clientId = "esp32-upstart-" + String((uint32_t)ESP.getEfuseMac(), HEX);

  Serial.print("Connecting to MQTT...");
  if (mqtt.connect(clientId.c_str())) {
    Serial.println(" connected.");
  } else {
    Serial.print(" failed, state=");
    Serial.println(mqtt.state());
  }
}

void setup() {
  Serial.begin(115200);
  analogReadResolution(12);

  filesystemReady = LittleFS.begin(true);
  if (!filesystemReady) {
    Serial.println("FATAL: LittleFS mount failed. Offline buffering unavailable.");
  } else {
    Serial.println("LittleFS ready. Existing offline queue preserved.");
  }

  WiFi.mode(WIFI_STA);
  mqtt.setServer(MQTT_HOST, MQTT_PORT);
  mqtt.setSocketTimeout(2);

  // Let the first timed connection attempt happen immediately.
  lastWiFiAttemptAt = millis() - WIFI_RETRY_INTERVAL_MS;
  lastMqttAttemptAt = millis() - MQTT_RETRY_INTERVAL_MS;
  lastSampleAt = millis();
}

void loop() {
  startWiFiIfNeeded();
  connectMqttIfNeeded();

  if (mqtt.connected()) {
    mqtt.loop();
    publishQueuedReadings();
  }

  unsigned long now = millis();
  if (now - lastSampleAt >= SAMPLE_INTERVAL_MS) {
    lastSampleAt = now;

    String reading = makeReading();
    if (appendToQueue(reading)) {
      // If connected, the new reading can be sent now; otherwise it remains
      // in LittleFS until connectivity returns.
      publishQueuedReadings();
    }
  }

  // No delay(): Wi-Fi/MQTT retries, sensor sampling and queue delivery
  // are checked repeatedly without intentionally pausing the main loop.
}
