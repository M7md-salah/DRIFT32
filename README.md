# DRIFT32

**DRIFT32** is an ESP32-powered arcade drifting game that combines a physical joystick, a 128 x 64 OLED display, and a browser-based pseudo-3D racing experience.

The project has two versions:

| Version | Description |
| --- | --- |
| [V0.0](./V0.0) | Standalone OLED racing game controlled directly by the joystick. |
| [V0.1](./V0.1) | Browser game served by the ESP32 over Wi-Fi, with WebSocket controls and an OLED telemetry display. |

<p align="center">
  <img src="./docs/web_game.png" alt="DRIFT32 browser game screenshot" width="900">
</p>

## Features

- Pseudo-3D racing with curves, changing road sections, weather, and off-road handling
- Real-time steering and throttle controlled by a physical joystick
- Grip and drift modes with smoke, skid marks, and combo scoring
- Live speed, time, score, road condition, and drifting state
- Dynamic engine, tire, and rain audio in the browser
- Wireless connection through an ESP32 access point
- OLED telemetry with speed, RPM, timer, road state, and connection status
- Standalone mode for playing on the OLED without a browser

## V0.1: Web + Hardware Controller

V0.1 turns the ESP32 into both a Wi-Fi access point and a game controller.

1. Connect your phone or computer to the Wi-Fi network:
   - **SSID:** `DRIFT32`
   - **Password:** `12345678`
2. Open `http://192.168.4.1`
3. Press **ENABLE SOUND** if you want engine and tire audio.
4. Use the joystick to steer and accelerate.
5. Push the joystick button to switch between grip and drift.

The browser receives steering, throttle, and button events through WebSockets. Telemetry is sent back to the ESP32, where it is shown on the OLED.

### Browser Controls

| Device | Action |
| --- | --- |
| Joystick X-axis | Steer |
| Joystick Y-axis | Accelerate or reduce throttle |
| Joystick button | Toggle drift mode |
| Reset button | Restart the browser game |
| Enable Sound button | Start or mute generated Web Audio |

The OLED displays the timer, road condition, ESP32 connection status, speed, drift/grip state, and a live RPM bar.

## Hardware

### Components

- ESP32 development board
- SSD1306 128 x 64 I2C OLED display
- Analog XY joystick module with push button
- Jumper wires
- USB cable or external 5 V power source

### Wiring

<p align="center">
  <img src="./docs/wiring_Diagram.png" alt="DRIFT32 ESP32 OLED and joystick wiring diagram" width="900">
</p>

| Module | ESP32 pin |
| --- | --- |
| Joystick X | GPIO 34 |
| Joystick Y | GPIO 35 |
| Joystick switch | GPIO 25 |
| Joystick VCC | 3.3 V or 5 V, according to its rating |
| Joystick GND | GND |
| OLED SDA | GPIO 21 |
| OLED SCL | GPIO 22 |
| OLED VCC | 3.3 V |
| OLED GND | GND |

The joystick switch is configured with `INPUT_PULLUP`, so it is active low.

> **Tip:** Verify the pinout printed on your specific ESP32 board. GPIO 34 and GPIO 35 are inputs only and are suitable for the joystick axes.

## How to Run

### Option A: V0.1 Browser Controller

1. Install the Arduino IDE and add **ESP32 board support**.
2. Install these Arduino libraries:
   - **U8g2** for the OLED display
   - **WebSockets** by Markus Sattler for `<WebSocketsServer.h>`
3. Open `V0.1/Hardware Code/sketch_dec19b/sketch_dec19b.ino`.
4. Connect the ESP32 to your computer.
5. Select the ESP32 board and the correct serial port.
6. Upload the sketch.
7. Connect the OLED and joystick using the pinout above.
8. Reset the ESP32 and join the `DRIFT32` Wi-Fi network.

The ESP32 serves the game from embedded HTML, JavaScript, and Web Audio code. No external server or internet connection is required.

### Option B: V0.0 Standalone OLED Game

1. Install **U8g2** from the Arduino Library Manager.
2. Open `V0.0/Hardware/sketch_dec19a/sketch_dec19a.ino`.
3. Connect the ESP32, OLED, and joystick.
4. Upload the sketch.
5. Push the joystick forward to accelerate and press the joystick button to drift.

V0.0 is an independent, single-device version and does not create a Wi-Fi access point.

## Project Structure

```text
DRIFT32/
├── V0.0/
│   └── Hardware/
│       └── sketch_dec19a/
│           └── sketch_dec19a.ino
├── V0.1/
│   └── Hardware Code/
│       └── sketch_dec19b/
│           └── sketch_dec19b.ino
├── docs/
│   ├── web_game.png
│   └── wiring_Diagram.png
└── README.md
```

## How It Works

The ESP32 handles hardware input and telemetry. In V0.1, it sends the joystick axes and button events to the browser 40 times per second. The browser runs a 640 x 360 Canvas game at a target of 60 FPS and sends back speed, score, timer, road state, drift state, and RPM data.

The browser calculates the road perspective, steering, curves, weather, smoke, skid marks, collision behavior, and HUD updates. The ESP32 receives the telemetry through port 81 and renders a compact version on the OLED over I2C.

## Troubleshooting

### The ESP32 Wi-Fi network does not appear

- Reconnect or reset the ESP32 after uploading V0.1.
- Check that the ESP32 entered station or access-point mode successfully.
- Verify that the Wi-Fi antenna and ESP32 board selection are correct.

### The game page does not load

- Confirm that you are connected to `DRIFT32`.
- Open `http://192.168.4.1` rather than an HTTPS address.
- Disconnect from a VPN or disable any captive-network browser proxy.
- Reset the ESP32 and refresh the page.

### The OLED stays blank

- Confirm the SDA and SCL wiring.
- Verify that the OLED is 128 x 64 and uses I2C.
- Test the I2C address; the sketch uses the U8g2 SSD1306 non-name I2C constructor.
- Check 3.3 V power and ground connections.

### Steering or throttle is reversed

The joystick is calibrated automatically at startup. Hold it in the center while the ESP32 begins, and adjust the `INV_X` or `INV_Y` values in the sketch if needed.

### The joystick is unstable

- Keep the joystick's 5 V/3.3 V pin compatible with the ESP32 inputs.
- Route its signal wires away from motor or power wiring.
- Confirm that the joystick's center position is stable during calibration.

## Built With

- ESP32 Arduino Core
- C++ / Arduino
- HTML5 Canvas
- JavaScript
- WebSockets
- Web Audio API
- U8g2

## License

No license has been added to this repository yet. Add a license file before reusing or distributing the project.
