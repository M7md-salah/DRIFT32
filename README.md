<div align="center">

<img src="https://readme-typing-svg.demolab.com?font=Fira+Code&weight=700&pause=1000&color=38BDF8&center=true&vCenter=true&random=false&width=435&lines=DRIFT32;ESP32+Drifting+Game;Ride.+Drift.+Dominate." alt="Typing SVG" />

![License: MIT](https://img.shields.io/badge/License-MIT-green.svg)
![Platform](https://img.shields.io/badge/Platform-ESP32-blue)
![Language](https://img.shields.io/badge/Language-C%2B%2B%20%7C%20JavaScript-orange)
![Status](https://img.shields.io/badge/Status-Active-brightgreen)

**A pseudo-3D arcade drifting experience powered by ESP32** 🏎️💨

</div>

**DRIFT32** combines a physical joystick, a 128 × 64 OLED display, and a browser-based pseudo-3D racing experience.

## 🚀 Versions

| Version | Description |
| --- | --- |
| [V0.0](./V0.0) | Standalone OLED racing game controlled directly by the joystick. |
| [V0.1](./V0.1) | Browser game served by the ESP32 over Wi-Fi, with WebSocket controls and OLED telemetry. |

<p align="center">
  <img src="./docs/web_game.png" alt="DRIFT32 browser game screenshot" width="900">
</p>

## ✨ Features

- 🏁 Pseudo-3D racing with curves and changing road sections
- 🎮 Real-time joystick steering and throttle
- 💨 Grip and drift modes with smoke, skid marks, and combo scoring
- 🌧️ Weather effects and off-road handling
- 📊 Live speed, time, score, road condition, and drifting state
- 🔊 Dynamic engine, tire, and rain audio
- 📡 Wireless control through an ESP32 access point
- 🖥️ OLED telemetry with speed, RPM, timer, road state, and connection status
- 🔌 Standalone mode for OLED-only gameplay

## 🌐 V0.1: Web + Hardware Controller

V0.1 turns the ESP32 into both a Wi-Fi access point and a game controller.

1. Connect your phone or computer to the Wi-Fi network:
   - **SSID:** `DRIFT32`
   - **Password:** `12345678`
2. Open `http://192.168.4.1`
3. Press **ENABLE SOUND** if you want engine and tire audio
4. Use the joystick to steer and accelerate
5. Push the joystick button to switch between grip and drift modes

The browser receives steering, throttle, and button events through WebSockets. Telemetry is sent back to the ESP32 and displayed on the OLED.

### 🎮 Browser Controls

| Device | Action |
| --- | --- |
| Joystick X-axis | Steer |
| Joystick Y-axis | Accelerate or reduce throttle |
| Joystick button | Toggle drift mode |
| Reset button | Restart the browser game |
| Enable Sound button | Start or mute generated Web Audio |

Keyboard and touch controls are also available:

| Input | Action |
| --- | --- |
| Arrow keys or W/A/S/D | Steer and throttle/brake |
| Space | Toggle grip/drift mode |
| R | Reset the browser game |
| On-screen buttons | Mobile steering, throttle, brake, and drift |

The OLED displays the timer, road condition, ESP32 connection status, speed, drift/grip state, and a live RPM bar.

## 🔧 Hardware

### 🧰 Components

- ESP32 development board
- SSD1306 128 × 64 I2C OLED display
- Analog XY joystick module with push button
- Jumper wires
- USB cable or external 5 V power source

See [docs/BOM.md](./docs/BOM.md) for quantities and suggested specifications.

### 🔌 Wiring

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

> [!TIP]
> The joystick switch uses `INPUT_PULLUP`, so it is active low. Verify the pinout on your specific ESP32 board. GPIO 34 and GPIO 35 are inputs only and are suitable for the joystick axes.

## 🛠️ How to Run

### Option A: V0.1 Browser Controller

1. Install the Arduino IDE and add ESP32 board support.
2. Install these Arduino libraries:
   - **U8g2** for the OLED display
   - **WebSockets** by Markus Sattler for `<WebSocketsServer.h>`
3. Open `V0.1/Hardware Code/sketch_dec19b/sketch_dec19b.ino`
4. Connect the ESP32 to your computer
5. Select the ESP32 board and the correct serial port
6. Upload the sketch
7. Connect the OLED and joystick using the pinout above
8. Reset the ESP32 and join the `DRIFT32` Wi-Fi network

The browser source of truth is `V0.1/Web/`. After changing `index.html` or `game.js`, run:

```sh
python3 tools/check_web_sync.py --write
python3 tools/check_web_sync.py
```

The ESP32 serves the game from embedded HTML, JavaScript, and Web Audio code. No external server or internet connection is required.

### Option B: V0.0 Standalone OLED Game

1. Install **U8g2** from the Arduino Library Manager
2. Open `V0.0/Hardware/sketch_dec19a/sketch_dec19a.ino`
3. Connect the ESP32, OLED, and joystick
4. Upload the sketch
5. Push the joystick forward to accelerate
6. Press the joystick button to drift

V0.0 is an independent, single-device version and does not create a Wi-Fi access point.

## 📁 Project Structure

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
│   ├── BOM.md
│   ├── web_game.png
│   └── wiring_Diagram.png
├── tools/
│   └── check_web_sync.py
├── LICENSE
├── platformio.ini
└── README.md
```

## ⚙️ How It Works

### 🧩 System Architecture

```mermaid
flowchart LR
    J["Joystick<br/>X / Y / Button"] -->|ADC + 340 dead-zone| E["ESP32"]
    E -->|25 ms WebSocket packets| B["Browser Game<br/>640 × 360 Canvas"]
    B -->|100 ms telemetry| E
    E -->|I2C U8g2| O["128 × 64 OLED"]
    B -->|requestAnimationFrame| R["Road, Physics, HUD + Audio"]

    subgraph ESP32["ESP32 services"]
        E
        WS["Web server :80"]
        AP["Wi-Fi SoftAP"]
        WSS["WebSocket :81"]
    end

    AP --> B
    WS --> B
    WSS --> B
```

The ESP32 does not run the racing simulation. It provides the Wi-Fi access point and web server, reads the joystick, smooths the normalized axes, and relays both control input and browser telemetry.

```mermaid
sequenceDiagram
    participant ESP as ESP32
    participant Browser
    participant OLED

    Browser->>ESP: HTTP request /
    ESP-->>Browser: Embedded HTML + CSS + JavaScript
    loop Every 25 ms
        ESP->>Browser: smoothed X, Y, button
    end
    loop Every frame
        Browser->>Browser: update physics and draw Canvas
    end
    loop Every 100 ms
        Browser->>ESP: speed, clock, drift, road, RPM
        ESP->>OLED: render compact telemetry
    end
```

### 🧮 The Main Equations

The joystick is converted from the ESP32's 12-bit ADC range into a direction from `-1` to `1`. Inputs inside the 340-count dead zone become zero.

$$
\operatorname{norm}(d) =
\begin{cases}
\dfrac{d-DZ}{4095-mid-DZ}, & d>DZ \\
\dfrac{d+DZ}{mid-DZ}, & d<-DZ \\
0, & |d|\leq DZ
\end{cases}
$$

The browser clamps the resulting speed to `0 ≤ speed ≤ 240 km/h`. Acceleration, braking, coast, and off-road penalty are separate frame-based updates:

$$
\Delta s =
\begin{cases}
95\,ty\,\Delta t, & ty>0.08 \\
155\,ty\,\Delta t, & ty<0 \\
-14\,\Delta t, & ty=0
\end{cases}
\qquad
\Delta s_{off}=-55\,\Delta t \quad (offroad,\ s>95)
$$

Steering combines joystick position, speed ratio, drift/grip mode, and the road curve. The normalized car position is clamped to the road and shoulder range:

$$
r=\frac{s}{240},\qquad
x_{n+1}=x_n+\left(
 tx\,P(r)-c\,r\,G_c
\right)\Delta t,\qquad
x_n\in[-1.32,1.32]
$$

where \(P=1.48G_r(0.28+0.92r)\) in drift mode and \(P=1.08(0.28+0.92r)\) in grip mode. \(G_r=1.28\) on wet road and \(1.0\) otherwise; \(G_c=1.18\) in drift mode and \(0.74\) in grip mode.

The pseudo-3D road uses a perspective parameter \(p\) from the horizon to the bottom of the screen:

$$
p=\frac{y-HZ}{H-HZ},\qquad
rw=18+265p
$$

$$
rc=\frac{W}{2}-x(185p+8)+c(1-p)^2 240
$$

Here, `rc` is the road center, `rw` is its half-width, `c` is the smooth road curve, and `Horizon / HZ` is `148 px`.

Drift scoring activates when all of these conditions are true:

$$
drift=
d \land s>28 \land |a|>0.2 \land !offroad
$$

while drift combo points grow approximately as:

$$
C \mathrel{+}= (0.38s+40|a|)\Delta t
$$

Finally, the OLED RPM bar is derived from browser telemetry:

$$
RPM=\operatorname{clamp}_{[0,100]}
\left(88r+12\max(0,t)\right)
$$

### ⏱️ Frame and Data Rates

| System | Update mechanism | Typical rate |
| --- | --- | --- |
| ESP32 joystick | `loop()` every 25 ms | 40 Hz |
| Browser physics and rendering | `requestAnimationFrame()` | up to 60 FPS |
| Browser telemetry | `setInterval(..., 100)` | 10 Hz |
| OLED render | U8g2 page loop | on ESP32 loop |

## 🩺 Troubleshooting

### The ESP32 Wi-Fi network does not appear

- Reconnect or reset the ESP32 after uploading V0.1.
- Check that the ESP32 entered access-point mode successfully.
- Verify that the Wi-Fi antenna and ESP32 board selection are correct.

### The game page does not load

- Confirm that you are connected to `DRIFT32`.
- Open `http://192.168.4.1` rather than an HTTPS address.
- Disconnect from a VPN or disable any captive-network browser proxy.
- Reset the ESP32 and refresh the page.

### The OLED stays blank

- Confirm the SDA and SCL wiring.
- Verify that the OLED is 128 × 64 and uses I2C.
- Test the I2C address; the sketch uses the U8g2 SSD1306 `NONAME` I2C constructor.
- Check 3.3 V power and ground connections.

### Steering or throttle is reversed

The joystick is calibrated automatically at startup. Hold it in the center while the ESP32 begins, and adjust the `INV_X` or `INV_Y` values in the sketch if needed.

### The joystick is unstable

- Keep the joystick's 5 V/3.3 V pin compatible with the ESP32 inputs.
- Route its signal wires away from motor or power wiring.
- Confirm that the joystick's center position is stable during calibration.

## 🧱 Built With

- ESP32 Arduino Core
- C++ / Arduino
- HTML5 Canvas
- JavaScript
- WebSockets
- Web Audio API
- U8g2

## 📜 License

This project is licensed under the MIT License.  
Copyright © 2026 Mohamed Salah Al Dien

## 👨‍💻 Author

**Mohamed Salah Al Dien**

<a href="https://www.linkedin.com/in/mohamed-salah-al-dien-556441262">
  <img src="https://img.shields.io/badge/LinkedIn-Connect-0A66C2?style=for-the-badge&logo=linkedin&logoColor=white" alt="LinkedIn profile" />
</a>

<div align="center">

Thanks for checking out **DRIFT32**! ⭐  
If you like this project, consider giving it a star.

</div>
