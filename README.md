# -IOT18-CowHealthMonitor-
# Cow Health Monitor

An IoT-based cattle health monitoring system that uses an ESP32-based collar and gateway to monitor temperature and movement activity. The system is designed to transmit sensor readings wirelessly, classify cattle health conditions, and provide remote monitoring through a Node-RED dashboard.

## 1. Introduction

Monitoring cattle health is important for identifying potential health problems at an early stage. However, manual monitoring requires continuous observation and may not capture changes in an animal's condition consistently.

**Cow Health Monitor** is an Internet of Things (IoT) project designed to support cattle health monitoring through a wearable collar. The system uses two ESP32 NodeMCU-32S boards, divided into:

- **Collar Node:** Collects sensor data using a DS18B20 temperature sensor and an MPU6050 motion sensor.
- **Gateway Node:** Receives sensor data, processes health status, and is designed to forward the results to an MQTT broker and Node-RED Dashboard 2.0.

The system uses the following communication architecture:

```text
DS18B20 + MPU6050
        |
        v
   Collar Node
     (ESP32)
        |
   painlessMesh
        |
        v
   Gateway Node
     (ESP32)
        |
    Wi-Fi / MQTT
        |
        v
    MQTT Broker
        |
        v
 Node-RED Dashboard
```

The main objectives are:
- Monitor cattle temperature periodically.
- Collect movement data to support activity monitoring.
- Classify cattle conditions into NORMAL, WARNING, CRITICAL, and OFFLINE.
- Provide remote configuration for temperature thresholds and sleep intervals.
- Reduce power consumption through ESP32 Deep Sleep.

## 2. Implementation

### 2.1 Hardware

The project uses the following hardware components:

| Component | Quantity | Function |
|---|---:|---|
| ESP32 NodeMCU-32S | 2 | Collar and Gateway controllers |
| DS18B20 | 1 | Temperature measurement |
| MPU6050 | 1 | Motion and activity sensing |

**Collar Node connections:**

| Sensor | ESP32 Pin | Interface |
|---|---|---|
| DS18B20 | GPIO 4 | 1-Wire |
| MPU6050 SDA | GPIO 21 | I2C |
| MPU6050 SCL | GPIO 22 | I2C |

The Gateway Node uses a second ESP32 to receive data and handle communication with the cloud platform.

### 2.2 Software and Technologies

The firmware is developed using Visual Studio Code with PlatformIO IDE and the Arduino framework.

| Technology / Library | Purpose |
|---|---|
| FreeRTOS | Task scheduling and concurrent execution |
| painlessMesh | Wireless communication between ESP32 nodes |
| ArduinoJson | JSON packet processing |
| DallasTemperature | DS18B20 temperature sensor interface |
| OneWire | DS18B20 communication protocol |
| Wire | I2C communication with MPU6050 |
| PubSubClient | MQTT communication |
| Node-RED Dashboard 2.0 | Monitoring and remote configuration |

### 2.3 Collar Node Firmware

The Collar Node performs sensor acquisition and wireless data transmission.

Its main functions include:

1. Initializing the DS18B20 and MPU6050 sensors.
2. Running a FreeRTOS `sensorTask` to collect sensor readings.
3. Using a FreeRTOS Queue to transfer sensor data between tasks.
4. Calculating an activity score from motion samples.
5. Packaging sensor readings into JSON messages.
6. Sending data to the Gateway through painlessMesh.
7. Receiving an acknowledgment (ACK) containing the configured sleep interval.
8. Entering Deep Sleep to reduce power consumption.

A one-shot Software Timer is also used to limit the active period while waiting for communication acknowledgment.

### 2.4 Gateway Node Firmware

The Gateway Node receives and processes data from the Collar Node.

Its main functions include:

- Receiving JSON messages through painlessMesh.
- Parsing incoming packets using ArduinoJson.
- Using FreeRTOS Queues to transfer sensor readings, cloud data, and system events.
- Classifying cattle conditions based on temperature and activity information.
- Using Mutex for shared configuration access.
- Using Binary Semaphore for reset-event synchronization.
- Using Software Timers for offline detection and automatic reset.
- Sending sensor and status information through MQTT using PubSubClient.

The Gateway also sends an ACK to the Collar Node, including the configured sleep interval.

### 2.5 Monitoring Dashboard

Node-RED Dashboard 2.0 is used as the monitoring interface. It is designed to display:

- Temperature readings.
- Movement activity information.
- Cattle health status.
- Temperature threshold configuration.
- Collar sleep interval configuration.

Remote configuration is transmitted through MQTT topics and processed by the Gateway.

## 3. Testing and Evaluation

Testing is conducted incrementally to evaluate sensor acquisition, wireless communication, data processing, and system integration.

### 3.1 Sensor Testing

- **DS18B20:** Temperature readings were successfully obtained by the Collar Node.
- **MPU6050:** Motion data acquisition was not successful during debugging. The I2C device was detected at address `0x69`, but the `WHO_AM_I` register returned `0x74` instead of the expected MPU6050 identity value `0x68`. Consequently, the sensor initialization did not complete correctly and the activity field was reported as `INVALID`.

### 3.2 Mesh Communication Testing

Communication between the Collar Node and Gateway Node through painlessMesh was successfully observed.

The Gateway received JSON packets containing the collar ID, temperature, activity value, and timestamp. It also returned ACK messages containing the sleep interval.

Example serial output:

```text
[mesh] dari 1196225109: id=1 temp=2600 act=255 ts=163
[mesh] ack -> 1196225109 sleep=60
```

In this example:
- `temp=2600` represents approximately 26.00 °C.
- `act=255` indicates invalid activity data.
- `sleep=60` indicates a 60-second sleep interval.

### 3.3 Gateway and MQTT Testing

The Gateway firmware includes Wi-Fi Station and MQTT functionality for cloud communication. However, the latest observed serial output only confirms that the Gateway started its Wi-Fi connection process. A successful Wi-Fi and MQTT connection has not yet been confirmed by the available debugging logs.

### 3.4 Testing Summary

| Test | Observed Result | Status |
|---|---|---|
| DS18B20 temperature reading | Temperature data successfully obtained | PASS |
| MPU6050 motion reading | Invalid I2C identity response; no valid activity samples | FAIL |
| painlessMesh communication | Gateway successfully receives sensor packets | PASS |
| ACK mechanism | Gateway sends ACK with sleep interval | PASS |
| Wi-Fi and MQTT | Connection not confirmed in the latest logs | PENDING |
| Node-RED integration | Requires confirmation against the latest running configuration | PENDING |
| Deep Sleep mechanism | Implemented in Collar firmware; full timing validation should be documented separately | IMPLEMENTED |

The results indicate that the sensor-to-Gateway mesh communication is operational, while the MPU6050 and cloud communication still require further verification.

## 4. Conclusion

Cow Health Monitor has been developed as an IoT-based cattle monitoring prototype using two ESP32 boards. The system integrates temperature sensing, wireless mesh communication, FreeRTOS task management, and a Gateway architecture intended for MQTT-based remote monitoring.

Testing confirms that the DS18B20 can provide temperature readings and that painlessMesh communication and the ACK mechanism between the Collar and Gateway operate as intended. However, the MPU6050 has not yet produced valid motion data due to an I2C identification issue. The latest debugging logs also do not yet confirm successful Wi-Fi and MQTT connectivity.

Future improvements include resolving the MPU6050 communication issue, validating the complete MQTT and Node-RED integration, and conducting further testing of activity classification, offline detection, and power consumption.

## References

1. Espressif Systems, "ESP32 Series Datasheet," Version 4.6, 2024. [Online]. Available: https://www.espressif.com/sites/default/files/documentation/esp32_datasheet_en.pdf
2. InvenSense Inc., "MPU-6000 and MPU-6050 Product Specification," Revision 3.4, 2013.
3. Analog Devices / Maxim Integrated, "DS18B20 Programmable Resolution 1-Wire Digital Thermometer Datasheet," Revision 6, 2019.
4. FreeRTOS, "FreeRTOS Kernel Documentation." [Online]. Available: https://www.freertos.org/Documentation/RTOS_book.html
5. painlessMesh Contributors, "painlessMesh Documentation." [Online]. Available: https://gitlab.com/painlessMesh/painlessMesh
6. OpenJS Foundation, "Node-RED Documentation." [Online]. Available: https://nodered.org/docs/
7. OASIS, "MQTT Version 3.1.1 / 5.0 Protocol Specification." [Online]. Available: https://mqtt.org/

---

**Repository:** https://github.com/Haitsams/IOT18-CowHealthMonitor.git
