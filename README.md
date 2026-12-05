# WiimoteToVPAD (Aroma Plugin)

**WiimoteToVPAD** (`v1.5`) is a lightweight Wii U Aroma plugin (`.wps`) that translates a synced Bluetooth **Wii Remote + Nunchuk**—including its IR Sensor Bar pointer, 360° Nunchuk analog stick, and buttons—directly into **Wii U GamePad (`VPAD`)** inputs.

It requires **no Mayflash DolphinBar, Titan Two, HID to VPAD, or PC bridge**—just an official Wii Sensor Bar plugged into the Wii U and a paired Wii Remote + Nunchuk.

---

## Features

* **Two Aiming Modes:**
  * **IR-to-Touch Mode (Default):** Converts Wii Remote IR pointing into GamePad touchscreen taps and drags—built for ***Kid Icarus: Uprising* (3Dii U)**, **Nintendo DS Virtual Console** (*Metroid Prime Hunters*, *Zelda: Phantom Hourglass*, *Okamiden*), and ***Kirby and the Rainbow Curse***.
  * **IR-to-Gyro Mode:** Converts Wii Remote IR pointing into GamePad gyroscope pitch/yaw—built for ***Star Fox Zero*** and ***Splatoon***.
* **Aroma Config Menu & SD Persistence:** Adjust Aiming Mode, Always-Touch, 4:3 DS Bounds, IR Sensitivity, and Pointer Smoothing directly inside Aroma's overlay menu (`L + D-Pad Down + Minus`), with settings saved automatically to `sd:/wiiu/environments/aroma/plugins/config/WiimoteToVPAD.json`.
* **True 360° Analog Movement:** Maps the Nunchuk analog stick directly to the GamePad Left Stick (`VPAD_L_STICK`).
* **Safe by Default (No Double-Inputs):** Starts **PAUSED** on boot and automatically resets to **PAUSED** when exiting an app. When active, it mutes native Wii Remote reads (`KPADRead` / `KPADReadEx`) on Channel 0 so games never register phantom Player 2 inputs.
* **4:3 DS Virtual Console Aspect Ratio Toggle:** Clamps horizontal touch boundaries (`1380.0f` vs. `1850.0f`) so pointing at the edges of a centered 4:3 DS screen doesn't overshoot.
* **On-Screen Notifications:** Displays Aroma toast notifications via `NotificationModule` whenever modes or toggles change.

---

## Installation

1. **Upload the Plugin:**
   Copy **`WiimoteToVPAD.wps`** to your Wii U SD card via FTP or SD reader:
   ```text
   sd:/wiiu/environments/aroma/plugins/WiimoteToVPAD.wps
   ```
   *(Do not upload `WiimoteToVPAD.elf` or `.map` files.)*
2. **Verify `NotificationModule`:**
   Confirm that `NotificationModule.wms` exists in:
   ```text
   sd:/wiiu/environments/aroma/modules/NotificationModule.wms
   ```
3. **Reboot Your Wii U:**
   Restart the console into Aroma. You can verify the plugin loaded by pressing **L + D-Pad Down + Minus (`-`)** on the GamePad to open the Aroma Config Menu and checking for **`WiimoteToVPAD v1.5`**.

---

## Aroma Config Menu Options

Open the Aroma Config Menu anytime by pressing **`L + D-Pad Down + Minus (-)`** on the Wii U GamePad and selecting **WiimoteToVPAD**:

| Setting | Options / Range | Default | Description |
| :--- | :--- | :--- | :--- |
| **Aiming Mode** | `IR-to-Touch` / `IR-to-Gyro` | `IR-to-Touch` | Chooses whether IR pointing controls the GamePad touchscreen or gyroscope |
| **Always-Touch (No Hold B)** | `ON` / `OFF` | `OFF` | Keeps touchscreen active continuously without needing to hold the `B` trigger |
| **4:3 DS Screen Bounds** | `ON` / `OFF` | `OFF` | Narrows horizontal touch bounds (`1380.0f`) to match centered 4:3 DS Virtual Console windows |
| **IR Sensitivity (%)** | `50%` – `200%` | `100%` | Scales IR pointer reach so you can hit screen edges with smaller wrist movements |
| **Pointer Smoothing (%)** | `0%` – `85%` | `35%` | Reduces IR cursor jitter (`0%` = raw instant response, higher = smoother drag) |

All changes made in the Config Menu or via in-game hotkeys are automatically saved to your SD card.

---

## Controls & Button Mapping

| Wii Remote / Nunchuk | Wii U GamePad (`VPAD`) | Notes |
| :--- | :--- | :--- |
| **Nunchuk Analog Stick** | **Left Analog Stick** | 360° analog steering/movement (with deadzone) |
| **Nunchuk `Z`** | **`L` Button** | Primary shoot in *Kid Icarus: Uprising* |
| **Nunchuk `C`** | **`ZL` Button** | Dodge / Lock-on / Secondary action |
| **Wii Remote `B`** | **Touchscreen Hold + `ZR`** | Holds touch down while pointing in IR-to-Touch mode |
| **Wii Remote `A`** | **`A` Button** | Confirm / Interact |
| **Wii Remote `1`** | **`X` Button** | Action / Menu |
| **Wii Remote `2`** | **`Y` Button** | Action / Recenter |
| **Wii Remote D-Pad** | **GamePad D-Pad** | Menu navigation / Flight maneuvers |
| **Wii Remote `+` / `-` / `Home`** | **GamePad `+` / `-` / `Home`** | System & pause buttons |

---

## In-Game Hotkeys

All hotkeys use **`-` (Minus)** as a modifier button on the Wii Remote:

| Combo | Action | Description |
| :--- | :--- | :--- |
| **`-` + `A`** | **Activate / Pause Plugin** | Toggles between **ACTIVE (GamePad Mode)** and **PAUSED (Native Wiimote)** |
| **`-` + `1`** | **Switch Aim Mode** | Toggles between **IR-to-Touch** (*Kid Icarus* / DS) and **IR-to-Gyro** (*Star Fox Zero*) |
| **`-` + `2`** | **Toggle Always-Touch** | Aims continuously with IR pointer without needing to hold `B` |
| **`-` + `D-Pad Up`** | **Toggle Aspect Bounds** | Switches between **16:9 Fullscreen** and **4:3 DS Virtual Console** touch width |

---

## Quick Usage Guide

1. Sync your **Wii Remote + Nunchuk** to Player 1 (`KPAD_CHAN_0`) and ensure your **Wii Sensor Bar** is plugged into the console.
2. Launch your game (the plugin starts **PAUSED** so you can navigate the Wii U Menu normally).
3. Once in-game, press **`-` + `A`** to activate `WiimoteToVPAD`.
4. Press **`-` + `1`** if you need **IR-to-Gyro** (*Star Fox Zero*), or **`-` + `D-Pad Up`** if you are playing a centered **4:3 DS Virtual Console** game.
5. Open the Aroma Config Menu (**`L + D-Pad Down + Minus`** on the GamePad) anytime to fine-tune **IR Sensitivity** and **Pointer Smoothing**.
6. Press **`-` + `A`** again anytime to pause the plugin when navigating menus or setting the remote down.

---

## Building from Source (Docker)

### Project Layout
```text
WiimoteToVPAD/
├── Dockerfile
├── Makefile
├── README.md
└── src/
    └── main.cpp
```

### Build Commands (macOS / Linux / Windows)
1. **Build the `devkitPPC` + `WUPS` + `WUMS` Docker image once:**
   ```bash
   docker build --platform linux/amd64 -t wiimote-vpad-builder .
   ```
2. **Compile `WiimoteToVPAD.wps`:**
   ```bash
   docker run --rm --platform linux/amd64 -v "${PWD}:/project" wiimote-vpad-builder make clean && docker run --rm --platform linux/amd64 -v "${PWD}:/project" wiimote-vpad-builder make
   ```
