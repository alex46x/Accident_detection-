# SENTINEL V1.0 — Phase 4 SIM900A GSM Wiring Guide

## Connections (ESP32-S3 N16R8 ↔ SIM900A)

| SIM900A Pin | Connection | Notes |
|---|---|---|
| **VCC / 5V / VBAT** | Dedicated **2A–3A** buck converter (4.0–4.2 V or 5 V per board) | **NEVER** power SIM900A from ESP32 3.3 V or 5 V pin; add 470–1000 µF decoupling cap |
| **GND** | Common GND | Must share ground with ESP32-S3 and power supply |
| **TXD** | **GPIO 15** (`PIN_GSM_RX`) | **Verify TXD idle voltage!** Use level shifter or resistor divider if > 3.3 V |
| **RXD** | **GPIO 16** (`PIN_GSM_TX`) | ESP32 TX → SIM900A RX (use level shifter if board is 5 V-only) |

## Pre-Test Checklist
1. Set `EMERGENCY_CONTACT_PRIMARY` in [config.h](file:///d:/Uni%20Project/Labid_Accident_detc/firmware/include/config.h) to a valid test phone number before flashing.
2. Insert an active **2G-capable SIM card** (verify 2G GSM availability with your Bangladesh mobile operator; disable SIM PIN lock).
3. Attach the GSM antenna before powering SIM900A.
