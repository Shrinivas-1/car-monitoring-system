# 🚗 Car Monitoring and Controlling System

A model car that checks the driver's breath before starting, shows its live speed, and stops the motors when it detects a crash. Built with an ESP32.

<p align="center">
  <img src="images/car-top.jpg" alt="Model car with ESP32, sensors, motor driver and LCD" width="700">
</p>

## Features

- **Breath check before starting:** the motors stay off if the gas sensor reading is above the alcohol limit
- **Crash detection:** the MPU6050 detects a sudden shock, then the motors stop and the car stays locked
- **Live speed:** a Hall sensor counts wheel turns and the LCD shows the speed in km/h
- **Drive control:** forward, backward, left, right, stop and three speed levels
- **LCD messages:** the driver sees each step, such as "Vehicle Locked" or "Crash Detected"

## How it works

```mermaid
flowchart TD
    A[Main switch ON] --> B[Driver blows into the sensor]
    B --> C{Reading above alcohol limit?}
    C -- Yes --> D[Motors stay off and the check repeats]
    D --> B
    C -- No --> E[System ready to drive]
    E --> F[LCD shows live speed]
    F --> G{Crash detected?}
    G -- No --> F
    G -- Yes --> H[Motors stop and car locks]
    H --> I[Turn the switch OFF to reset]
```

## Components

- ESP32 development board
- L298N motor driver
- 4-wheel chassis with BO motors
- MQ135 gas sensor
- MPU6050 accelerometer and gyroscope
- HW-484 Hall sensor and a magnet on the wheel
- 16x2 I2C LCD
- Main switch
- 18650 battery pack

## Wiring

![Wiring diagram](images/wiring-diagram.png)

| Component | Pin | Connects to |
|---|---|---|
| L298N | IN1, IN2 | GPIO 14, GPIO 4 |
| L298N | IN3, IN4 | GPIO 18, GPIO 19 |
| L298N | ENA, ENB | GPIO 25, GPIO 26 |
| L298N | 12V, GND | Battery +, common ground |
| MPU6050 | VCC, GND | 3V3, GND |
| MPU6050 | SDA, SCL | GPIO 21, GPIO 22 |
| MPU6050 | AD0 | GND |
| LCD | VCC, GND | 5V, GND |
| LCD | SDA, SCL | GPIO 21, GPIO 22 |
| Hall sensor | VCC, GND, DO | 3V3, GND, GPIO 34 |
| MQ135 | VCC, GND, AO | 5V, GND, GPIO 35 |
| Main switch | Two terminals | GPIO 33, GND |

> **Notes:** Remove the ENA and ENB jumpers on the L298N so the ESP32 can control the speed. ESP32 pins are rated for 3.3V, so a voltage divider is recommended on the MQ135 AO pin when the sensor runs on 5V.

## How to run

1. In Arduino IDE, install the **esp32** board package, version 3.0 or later.
2. Install the **LiquidCrystal I2C** library.
3. Open `car_monitoring_system/car_monitoring_system.ino`, select your ESP32 board and upload.
4. Open Serial Monitor at 115200 baud.
5. Turn on the main switch and follow the LCD messages.
6. Send these commands to drive:

| Command | Action |
|---|---|
| `F` / `B` | Forward / Backward |
| `L` / `R` | Left / Right |
| `S` | Stop |
| `1` / `2` / `3` | Slow / Medium / Fast |

If the LCD stays blank, change its address in the code from `0x27` to `0x3F`.

## Current limitations

- This is a learning model, not a certified alcohol tester or vehicle safety device.
- The MQ135 is a general gas sensor, so other gases can also raise the reading.
- If the driver does not blow, the system treats the reading as clean.
- Driving commands need a USB serial connection.

## Future improvements

- Use an MQ-3 sensor, which is made for alcohol detection
- Require a proper breath before the car can start
- Add Bluetooth or Wi-Fi control
- Send an emergency message with the location after a crash

## Demo

[View the project on LinkedIn](https://lnkd.in/p/d8AmSKbz)

<p align="center">
  <img src="images/car-side.jpg" alt="Model car from the side" width="600">
</p>

## Author

**Shrinivas Mugardand** · [GitHub](https://github.com/Shrinivas-1) · [LinkedIn](https://www.linkedin.com/in/shrinivas-mugardand-b6b9ab32a)
