# ESP32 MQTT Telemetry with Offline Buffering

## Project brief
Send sensor readings over Wi-Fi using MQTT, recover from unreliable network connections, and retain readings locally while offline. When the connection returns, the ESP32 attempts to publish queued readings in order.

## Requirements covered
- Data published over Wi-Fi using MQTT.
- Wi-Fi and MQTT reconnect attempts are scheduled using `millis()`.
- Sensor readings are saved to ESP32 LittleFS while offline.
- Queued readings are published after reconnection.
- A record is removed from the local queue only after `mqtt.publish()` reports success.
- Serial Monitor output provides evidence of buffering and publishing.

## Hardware
- ESP32 development board
- Analog sensor or potentiometer connected to GPIO 34
- USB cable and Wi-Fi access point

For a first test, use a potentiometer: connect its two outer pins to 3.3 V and GND, and its middle pin to GPIO 34. Do not apply more than 3.3 V to an ESP32 GPIO.

## Software
- Arduino IDE
- ESP32 board support package
- PubSubClient library by Nick O'Leary
- ESP32 LittleFS support (included with the ESP32 Arduino core)

## Configure
Open `src/esp32_mqtt_offline_buffer.ino` and replace:
- `YOUR_WIFI_NAME`
- `YOUR_WIFI_PASSWORD`
- `YOUR_DEVICE_ID` in the MQTT topic

The sample uses `test.mosquitto.org` on port 1883 as a public demonstration broker. Public test brokers are not private or guaranteed to be available. For a real deployment, use a broker you control and configure authentication/TLS.

## MQTT topic and payload
Topic:
`upstartinterns/YOUR_DEVICE_ID/readings`

Example payload:
```json
{"device":"esp32-demo","seq":12,"uptime_ms":65000,"analog_raw":2048}
```

The `seq` field helps distinguish readings. `uptime_ms` is time since the ESP32 booted; it is not wall-clock time.

## How offline buffering works
1. Every 5 seconds, the ESP32 reads GPIO 34.
2. It appends the JSON reading to `/readings.txt` in LittleFS.
3. If Wi-Fi/MQTT is connected, the oldest queued record is published.
4. After `publish()` reports success, that first record is removed from the queue file.
5. If the network is unavailable or publish fails, the record remains queued for a later retry.
6. On reconnection, the loop continues draining the queue in order.

This is a simple demonstration queue. Power loss during a filesystem rewrite, a full flash partition, broker-side loss, and duplicate delivery around reconnects are not fully handled. For production, use a bounded queue, robust record IDs/acknowledgements, MQTT QoS 1 with application-level confirmation, TLS, credentials, and wear-aware storage.

## Upload steps
1. Install Arduino IDE and the ESP32 board package.
2. Install PubSubClient from Library Manager.
3. Open `src/esp32_mqtt_offline_buffer.ino`.
4. Select your ESP32 board and port.
5. Enter Wi-Fi credentials and a unique topic/device ID.
6. Upload and open Serial Monitor at 115200 baud.

## How to collect evidence that data arrives
1. Connect the ESP32 to Wi-Fi and open Serial Monitor.
2. Subscribe to the MQTT topic using MQTT Explorer or another MQTT client.
3. Confirm that JSON readings arrive approximately every 5 seconds.
4. Turn off the Wi-Fi access point or temporarily disconnect it.
5. Wait for at least two sampling intervals. Serial Monitor should show `Buffered:` records; the MQTT client should stop receiving new readings.
6. Restore Wi-Fi. Watch Serial Monitor for Wi-Fi/MQTT reconnection and `Published:` records.
7. Confirm that the queued readings arrive on the subscribed MQTT topic.
8. Capture screenshots of:
   - Serial Monitor showing readings buffered while offline.
   - MQTT client showing received JSON messages.
   - Serial Monitor showing reconnect and queued records being published.

Do not claim evidence has been captured until you have performed this test on hardware.

## Suggested repository structure
```text
esp32-mqtt-offline-buffer/
├── README.md
└── src/
    └── esp32_mqtt_offline_buffer.ino
```

## Submission summary
This project sends analog sensor readings over Wi-Fi using MQTT. It retries network connections, stores readings in ESP32 LittleFS during outages, and publishes the saved readings after connectivity returns. The README describes the design and the evidence procedure.
