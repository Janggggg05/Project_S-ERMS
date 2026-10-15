# S-ERMS — Smart Emergency Room Monitoring System

ระบบเฝ้าระวังและแจ้งเตือนสัญญาณชีพผู้ป่วยฉุกเฉินแบบเรียลไทม์ด้วย IoT จำลองสัญญาณชีพผู้ป่วย 4 เตียง ส่งผ่าน MQTT ให้ Node-RED ตัดสินสถานะตามเกณฑ์ บันทึกลง MySQL แสดงผลบน ThingsBoard / Grafana และสั่ง ESP32 ให้เปิดไฟสถานะและลำโพงแจ้งเตือน

An end-to-end IoT pipeline that monitors simulated vital signs for four ER beds, classifies each bed against clinical-style thresholds, stores the history, shows live and historical dashboards, and drives LED/buzzer alarms on ESP32 boards.

> The patient data is simulated (`simulator/patient_simulator.py`). Everything after the simulator — MQTT, Node-RED logic, MySQL, dashboards and ESP32 alarms — runs as it would with real sensors.

## Architecture

```
patient_simulator.py ──MQTT──► hospital/er/bed/{B01..B04}/vital
                                        │
                                   Node-RED
            ┌───────────────────────────┼───────────────────────────┐
            ▼                           ▼                           ▼
   threshold classifier           MySQL insert                ThingsBoard
            │                    (er_data.patient_vitals)      (live view)
            ▼                           │
hospital/er/bed/{id}/control            ▼
            │                        Grafana
            ▼                      (history)
   ESP32 ×2 — LEDs + buzzer
```

## Alarm logic

Node-RED classifies each reading from the vital signs themselves (not from the simulator's own label), then sends a command only when a bed's state changes:

| State | Rule (any one triggers) | Command | ESP32 output |
|---|---|---|---|
| Critical | HR ≥ 130 or ≤ 45, SpO₂ < 88 %, Temp ≥ 39.5 °C | `alarm` | red LED blinking + buzzer |
| Deteriorate | HR ≥ 100 or ≤ 55, SpO₂ < 94 %, Temp ≥ 38.0 °C | `monitor` | red LED steady |
| Stable | otherwise | `normal` | green LED |

The thresholds live at the top of the `Control`, `Status` and `Decision` function nodes.

## Repository layout

| Path | What it is |
|---|---|
| `simulator/patient_simulator.py` | Publishes HR, SpO₂ and temperature for 4 beds every 2 s. Each bed has a patient profile (respiratory, febrile, trauma, observation) and drifts between stable → deteriorate → critical. A watchdog restarts the process if publishing stalls |
| `dashboards/node_red_flow.json` | Node-RED flow: MQTT in/out, threshold classifier, MySQL insert, ThingsBoard forwarding |
| `dashboards/thingsboard_dashboard.json` | ThingsBoard real-time dashboard |
| `dashboards/grafana_dashboard.json` | Grafana historical dashboard |
| `firmware/SERMS_Output_12/` | ESP32 for beds B01–B02 |
| `firmware/SERMS_Output_34/` | ESP32 for beds B03–B04 |
| `sql/schema.sql` | MySQL table |
| `docs/` | Project poster and slides |

## Run it

1. **Database:** `mysql -u root -p < sql/schema.sql`
2. **Node-RED:** install `node-red-node-mysql`, then *Import → dashboards/node_red_flow.json* and set your broker and MySQL credentials in the config nodes
3. **ESP32:** open a sketch in `firmware/`, set `WIFI_STA_NAME`, `WIFI_STA_PASS` and `MQTT_SERVER`, install the `PubSubClient` and `ArduinoJson` libraries, then upload
4. **Simulator:**
   ```bash
   pip install paho-mqtt
   MQTT_BROKER=<your-broker-ip> python simulator/patient_simulator.py
   ```
5. **Dashboards:** import the JSON files into ThingsBoard and Grafana

## Results

Tested continuously for 2 days. No messages were lost over MQTT, dashboard values matched the source data within ±2 %, and the ESP32 alarms fired as soon as a bed crossed a threshold.

## Tech stack

Python · MQTT (paho-mqtt) · Node-RED · MySQL · ThingsBoard · Grafana · ESP32 (Arduino C++)

---
Nuttawan Inyaem (B6627225) and Chotika Sarabut (B6639372), Suranaree University of Technology
