# ---------------------------
#        library
# ---------------------------

import time
import json
import random
import os
import sys
import threading
from datetime import datetime as dt, timezone
import paho.mqtt.client as mqtt

# ---------------------------
#        MQTT setup
# ---------------------------

broker = os.getenv("MQTT_BROKER", "119.59.99.155")
port = int(os.getenv("MQTT_PORT", "8883"))

def on_connect(client, userdata, flags, rc):
    if rc == 0:
        print("✅ MQTT connected")
    else:
        print("❌ MQTT connect failed:", rc)

client = mqtt.Client()
client.on_connect = on_connect
client.connect(broker, port, 60)
client.loop_start()

# ---------------------------
#        State & Targets
# ---------------------------

Status_Stable = "stable"
Status_Deteriorate = "deteriorate"
Status_Critical = "critical"

STATE_SEQUENCE = [Status_Stable, Status_Deteriorate, Status_Critical]

STATE_DURATION = {
    Status_Stable: 15,   
    Status_Deteriorate: 12,
    Status_Critical: 10    
}

TARGETS = {
    Status_Stable:      {"hr": 75,  "spo2": 98, "temp": 36.6},
    Status_Deteriorate: {"hr": 105, "spo2": 92, "temp": 38.2},
    Status_Critical:    {"hr": 145, "spo2": 82, "temp": 39.8}
}

# ---------------------------
#        Watchdog
# ---------------------------

Watchdog_timeout = 15
last_heartbeat = time.time()
hb_lock = threading.Lock()

def watchdog():
    while True:
        time.sleep(2)
        with hb_lock:
            if time.time() - last_heartbeat > Watchdog_timeout:
                print("🔥 WATCHDOG TRIGGERED: rebooting process")
                os.execv(sys.executable, [sys.executable] + sys.argv)

# ---------------------------
#        Helper
# ---------------------------

def clamp(val, min_v, max_v):
    return max(min_v, min(max_v, val))

def update_vitals(profile, state, hr, s, t):
    target = TARGETS[state]
    
    hr_step = (target["hr"] - hr) * 0.15 + random.uniform(-1.5, 1.5)
    s_step  = (target["spo2"] - s) * 0.15 + random.uniform(-0.5, 0.5)
    t_step  = (target["temp"] - t) * 0.15 + random.uniform(-0.05, 0.05)

    if profile == "respiratory":
        s_step -= 0.5
    elif profile == "febrile":
        t_step += 0.05
    elif profile == "trauma":
        hr_step += random.uniform(-1, 1)

    return (
        clamp(hr + hr_step, 50, 165),
        clamp(s + s_step, 70, 100),   
        clamp(t + t_step, 35.5, 41.0)
    )

def update_state_by_time(bed):
    now = time.time()
    current = bed["state"]
    limit = STATE_DURATION[current] + bed["jitter"]

    if now - bed["state_since"] >= limit:
        bed["state_index"] = (bed["state_index"] + 1) % len(STATE_SEQUENCE)
        bed["state"] = STATE_SEQUENCE[bed["state_index"]]
        bed["state_since"] = now
        bed["jitter"] = random.uniform(-3, 3)
        print(f"🔄 Bed {bed['BED_ID']} changed to {bed['state'].upper()}")

# ---------------------------
#        Patient profiles
# ---------------------------

bed_ids = ["B01", "B02", "B03", "B04"]
profiles = ["observation", "respiratory", "febrile", "trauma"]
beds = {}

for bid in bed_ids:
    s_idx = random.randint(0, len(STATE_SEQUENCE)-1)
    beds[bid] = {
        "BED_ID": bid,
        "topic": f"hospital/er/bed/{bid}/vital",
        "profile": random.choice(profiles),
        "state_index": s_idx,
        "state": STATE_SEQUENCE[s_idx],
        "state_since": time.time() - random.randint(0, 10), 
        "jitter": random.uniform(-2, 2),
        "vital": {"hr": 75.0, "spo2": 98.0, "temp": 36.6}
    }

# ---------------------------
#        Main loop
# ---------------------------

threading.Thread(target=watchdog, daemon=True).start()

print("🏥 ER Patient Monitor Mock-up Started...")
try:
    while True:
        for bed_id, bed in beds.items():
            update_state_by_time(bed)

            v = bed["vital"]
            v["hr"], v["spo2"], v["temp"] = update_vitals(
                bed["profile"],
                bed["state"],
                v["hr"],
                v["spo2"],
                v["temp"]
            )

            payload = {
                "Bed_ID": bed_id,
                "State": bed["state"],
                "Profile": bed["profile"],
                "Heart_rate": round(v["hr"], 1),
                "SPO2": round(v["spo2"], 1),
                "Temperature": round(v["temp"], 1),
                "Timestamp": dt.now(timezone.utc).replace(tzinfo=None).isoformat()
            }

            client.publish(bed["topic"], json.dumps(payload), qos=1)

        with hb_lock:
            last_heartbeat = time.time()

        time.sleep(2)

except Exception as e:
    print("CRASH:", e)
    os.execv(sys.executable, [sys.executable] + sys.argv)