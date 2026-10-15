# S-ERMS — ระบบเฝ้าระวังและแจ้งเตือนสัญญาณชีพผู้ป่วยฉุกเฉินแบบเรียลไทม์

**Smart Emergency Room Monitoring System** ระบบ IoT ครบวงจรที่เฝ้าดูสัญญาณชีพของผู้ป่วยจำลอง 4 เตียง ส่งข้อมูลผ่าน MQTT ให้ Node-RED ตัดสินสถานะของแต่ละเตียงตามเกณฑ์ บันทึกประวัติลง MySQL แสดงผลบน ThingsBoard และ Grafana แล้วสั่งบอร์ด ESP32 ให้เปิดไฟสถานะและลำโพงแจ้งเตือน

> ข้อมูลผู้ป่วยเป็นข้อมูลจำลอง (`simulator/patient_simulator.py`) ส่วนที่เหลือทั้งหมด ได้แก่ MQTT, ตรรกะใน Node-RED, MySQL, แดชบอร์ด และการแจ้งเตือนบน ESP32 ทำงานแบบเดียวกับตอนใช้เซนเซอร์จริง

## สถาปัตยกรรม

```
patient_simulator.py ──MQTT──► hospital/er/bed/{B01..B04}/vital
                                        │
                                   Node-RED
            ┌───────────────────────────┼───────────────────────────┐
            ▼                           ▼                           ▼
     ตัดสินตามเกณฑ์              บันทึกลง MySQL                ThingsBoard
            │                  (er_data.patient_vitals)     (ดูแบบเรียลไทม์)
            ▼                           │
hospital/er/bed/{id}/control            ▼
            │                        Grafana
            ▼                     (กราฟย้อนหลัง)
     ESP32 ×2 — ไฟ LED + ลำโพง
```

## ตรรกะการแจ้งเตือน

Node-RED ตัดสินสถานะของแต่ละเตียงจากค่าสัญญาณชีพโดยตรง (ไม่ได้ใช้ป้ายสถานะที่ตัวจำลองส่งมา) และส่งคำสั่งไปที่ ESP32 เฉพาะตอนที่สถานะของเตียงเปลี่ยน

| สถานะ | เงื่อนไข (เข้าข้อใดข้อหนึ่ง) | คำสั่ง | ผลบน ESP32 |
|---|---|---|---|
| วิกฤต (Critical) | ชีพจร ≥ 130 หรือ ≤ 45, SpO₂ < 88 %, อุณหภูมิ ≥ 39.5 °C | `alarm` | ไฟแดงกะพริบ + ลำโพงดัง |
| อาการทรุด (Deteriorate) | ชีพจร ≥ 100 หรือ ≤ 55, SpO₂ < 94 %, อุณหภูมิ ≥ 38.0 °C | `monitor` | ไฟแดงติดค้าง |
| ปกติ (Stable) | นอกเหนือจากนั้น | `normal` | ไฟเขียว |

ค่าเกณฑ์อยู่ด้านบนสุดของ function node ชื่อ `Control`, `Status` และ `Decision`

## โครงสร้างโปรเจค

| ไฟล์ | หน้าที่ |
|---|---|
| `simulator/patient_simulator.py` | ส่งค่าชีพจร SpO₂ และอุณหภูมิของ 4 เตียงทุก 2 วินาที แต่ละเตียงมีโปรไฟล์ผู้ป่วยต่างกัน (ทางเดินหายใจ ไข้สูง บาดเจ็บ เฝ้าสังเกตอาการ) และค่อย ๆ เปลี่ยนจากปกติ → ทรุด → วิกฤต มี watchdog รีสตาร์ตโปรแกรมเองถ้าการส่งข้อมูลค้าง |
| `dashboards/node_red_flow.json` | Flow ของ Node-RED: รับ-ส่ง MQTT ตัดสินตามเกณฑ์ บันทึก MySQL และส่งต่อ ThingsBoard |
| `dashboards/thingsboard_dashboard.json` | แดชบอร์ดเรียลไทม์บน ThingsBoard |
| `dashboards/grafana_dashboard.json` | แดชบอร์ดกราฟย้อนหลังบน Grafana |
| `firmware/SERMS_Output_12/` | โค้ด ESP32 สำหรับเตียง B01–B02 |
| `firmware/SERMS_Output_34/` | โค้ด ESP32 สำหรับเตียง B03–B04 |
| `sql/schema.sql` | ตารางใน MySQL |
| `docs/` | โปสเตอร์และสไลด์นำเสนอ |

## วิธีรัน

1. **ฐานข้อมูล:** `mysql -u root -p < sql/schema.sql`
2. **Node-RED:** ติดตั้ง `node-red-node-mysql` แล้ว *Import → dashboards/node_red_flow.json* จากนั้นตั้งค่า broker และรหัส MySQL ใน config node
3. **ESP32:** เปิด sketch ในโฟลเดอร์ `firmware/` ใส่ค่า `WIFI_STA_NAME`, `WIFI_STA_PASS` และ `MQTT_SERVER` ติดตั้งไลบรารี `PubSubClient` กับ `ArduinoJson` แล้วอัปโหลดลงบอร์ด
4. **ตัวจำลองข้อมูล:**
   ```bash
   pip install paho-mqtt
   MQTT_BROKER=<IP ของ broker> python simulator/patient_simulator.py
   ```
5. **แดชบอร์ด:** import ไฟล์ JSON เข้า ThingsBoard และ Grafana

## ผลการทดสอบ

ทดสอบต่อเนื่อง 2 วัน ไม่มีข้อมูลสูญหายระหว่างส่งผ่าน MQTT ค่าที่แสดงบนแดชบอร์ดคลาดเคลื่อนจากข้อมูลต้นทางไม่เกิน ±2 % และ ESP32 แจ้งเตือนทันทีเมื่อค่าของเตียงใดเกินเกณฑ์

## เทคโนโลยีที่ใช้

Python · MQTT (paho-mqtt) · Node-RED · MySQL · ThingsBoard · Grafana · ESP32 (Arduino C++)

---
ณัฐวรรณ อินทร์แหยม (B6627225) และ Chotika Sarabut (B6639372) มหาวิทยาลัยเทคโนโลยีสุรนารี
