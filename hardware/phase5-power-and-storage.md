# SENTINEL V1.0 — Phase 5 Power Management & Offline Storage Guide

## Battery & Power-Loss Monitoring (`GPIO 2` / `ADC1_CH1`)

| Source | Divider | ESP32-S3 Pin | Notes |
|---|---|---|---|
| **Backup Battery (+)** (1S Li-Ion 3.3–4.2 V) | 100 kΩ (top) + 100 kΩ (bottom) to GND | **GPIO 2** | `BAT_DIVIDER_RATIO = 2.0` (4.2 V → 2.1 V, safe for ADC1) |
| **Vehicle 12 V** *(if monitoring main 12 V rail instead)* | 47 kΩ (top) + 10 kΩ (bottom) to GND | **GPIO 2** | Update `BAT_DIVIDER_RATIO = 5.7` and `BAT_EMPTY_V`/`BAT_FULL_V` in [config.h](file:///d:/Uni%20Project/Labid_Accident_detc/firmware/include/config.h) |

## Power Architecture Checklist
- **Automotive Input (12 V):** Inline fuse (2 A–3 A) → Reverse-polarity Schottky/MOSFET → TVS diode (e.g., SMBJ18A) → Buck converter (12 V → 5 V) → Backup battery charger (e.g., TP4056 + load-sharing diode OR-ing) → 3.3 V LDO/regulator for ESP32-S3 & dedicated 2 A+ rail for SIM900A.
- **NVS Persistence:** Up to 16 events (`StoredEvent`) are persisted in ESP32 NVS (`sentinel_store`). Unsynced `EMERGENCY` / `MANUAL_SOS` events are never overwritten and are automatically recovered on boot.
