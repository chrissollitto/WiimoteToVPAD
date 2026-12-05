# WiimoteToVPAD (Aroma Plugin)

**WiimoteToVPAD** is a Wii U Aroma plugin (`.wps`) that translates a synced Bluetooth **Wii Remote + Nunchuk**—including its IR Sensor Bar pointer, 360° Nunchuk analog stick, MotionPlus gyroscope, and buttons—directly into **Wii U GamePad (`VPAD`)** inputs.

It requires **no Mayflash DolphinBar, Titan Two, HID to VPAD, or PC bridge**—just a standard Wii Sensor Bar plugged into the Wii U and a paired Wii Remote + Nunchuk.

---

## Key Capabilities

* **Two Aiming Modes:**
  * **IR-to-Touch Mode (Default):** Maps Wii Remote IR pointing across the full `0–4095` edge-to-edge GamePad digitizer (`854×480` calibrated screen space)—ideal for ***Kid Icarus: Uprising* (3Dii U)**, **Nintendo DS Virtual Console** (*Metroid Prime Hunters*, *Zelda: Phantom Hourglass*, *Okamiden*), and ***Kirby and the Rainbow Curse***.
  * **Gyro / IR Mode:** Maps 3-axis rotational aiming to the GamePad's native gyroscope (`gyro` and `angle`)—ideal for ***Star Fox Zero***, ***Splatoon***, and ***Captain Toad: Treasure Tracker***.
* **Wii Remote Plus (MotionPlus) & Standard Wii Remote Support:**
  * **Wii Remote Plus / MotionPlus Attachment:** Uses native 3-axis gyroscope tracking (`X` pitch, `Y` yaw, `Z` roll) anywhere in the room, while passively using the Sensor Bar whenever visible to eliminate yaw drift.
  * **Original Wii Remote (Non-Plus):** Uses Sensor Bar IR pointing for `X` pitch and `Y` yaw, plus Sensor Bar horizon angle (with accelerometer gravity fallback) for `Z`-axis wrist roll.
* **True 360° Analog Movement:** Maps the Nunchuk analog stick directly to the GamePad Left Stick (`VPAD_L_STICK`).
* **Safe by Default (No Double-Inputs):** Starts **PAUSED** on boot and automatically resets to **PAUSED** when exiting an app. When active, it selectively mutes native Wii Remote inputs (`KPADRead` / `KPADReadEx`) on Player 1 so games never register phantom Player 2 inputs or false controller disconnect warnings.
* **4:3 DS Virtual Console Aspect Ratio Toggle:** Tightens horizontal touch bounds so pointing at the left and right borders of a centered 4:3 DS screen aligns cleanly without overshooting.
* **Aroma Config Menu & On-Screen Notifications:** Adjust sensitivity, smoothing, and defaults from the Aroma overlay menu (`L + D-Pad Down + Minus`) with automatic SD card persistence and toast notifications in GX2 games and the Wii U Menu.

---

## Installation

1. **Upload the Plugin:**
   Copy **`WiimoteToVPAD.wps`** to your Wii U SD card via FTP or SD reader:
   ```text
   sd:/wiiu/environments/aroma/plugins/WiimoteToVPAD.wps
   ```
   *(Do not upload `.elf` or `.map` files.)*
2. **Verify `NotificationModule`:**
   Confirm that `NotificationModule.wms` exists in:
   ```text
   sd:/wiiu/environments/aroma/modules/NotificationModule.wms
   ```
   *(Included by default with standard Aroma installations.)*
3. **Configure Sensor Bar Position:**
   In Wii U **System Settings → Wii Remote and Sensor Bar → Sensor Bar Position**, select **Above TV** or **Below TV** so `KPAD` centers your vertical IR aim automatically.
4. **Reboot Your Wii U:**
   Restart into Aroma. Press **`L` + `D-Pad Down` + `Minus (-)`** on your GamePad to open the Aroma Config Menu and verify **`WiimoteToVPAD`** is listed.

---

## Controls & Button Mapping

| Wii Remote / Nunchuk | Wii U GamePad (`VPAD`) | Notes |
| :--- | :--- | :--- |
| **Nunchuk Analog Stick** | **Left Analog Stick** | 360° analog steering/movement (with `0.08` deadzone) |
| **Nunchuk `Z`** | **`L` Button** | Primary shoot in *Kid Icarus: Uprising* |
| **Nunchuk `C`** | **`ZL` Button** | Dodge / Lock-on / Secondary action |
| **Wii Remote `B`** | **Touchscreen Hold + `ZR`** | Holds touch down while pointing in IR-to-Touch mode |
| **Wii Remote `A`** | **`A` Button** | Confirm / Interact (suppressed on `-` + `A` toggle until released) |
| **Wii Remote `1`** | **`X` Button** | Action / Menu |
| **Wii Remote `2`** | **`Y` Button** | Action / Recenter |
| **Wii Remote D-Pad** | **GamePad D-Pad** | Menu navigation / Flight maneuvers |
| **Wii Remote `+` / `-` / `Home`** | **GamePad `+` / `-` / `Home`** | System & pause buttons |

---

## In-Game Hotkeys

All hotkeys use **`-` (Minus)** as a modifier button on the Wii Remote (Player 1 / LED 1):

| Combo | Action | Description |
| :--- | :--- | :--- |
| **`-` + `A`** | **Activate / Pause Plugin** | Toggles between **ACTIVE (GamePad Mode)** and **PAUSED (Native Wiimote)** |
| **`-` + `1`** | **Switch Aim Mode** | Toggles between **IR-to-Touch** (*Kid Icarus* / DS) and **Gyro / IR** (*Star Fox Zero*) |
| **`-` + `2`** | **Toggle Always-Touch** | Aims continuously with IR pointer without needing to hold `B` |
| **`-` + `D-Pad Up`** | **Toggle Aspect Bounds** | Switches between **16:9 Fullscreen** and **4:3 DS Virtual Console** touch width |

---

## Aroma Config Menu Options

Open the Aroma Config Menu anytime by pressing **`L` + `D-Pad Down` + `Minus (-)`** on your Wii U GamePad and selecting **WiimoteToVPAD**. Settings are saved automatically to `sd:/wiiu/environments/aroma/plugins/config/WiimoteToVPAD.json`.

* **Aiming Mode:** Choose default startup mode (`IR-to-Touch` or `Gyro / IR`).
* **Always-Touch (No Hold B):** Enable continuous touchscreen dragging without holding `B`.
* **4:3 DS Screen Bounds:** Clamp horizontal touch scaling for centered 4:3 DS Virtual Console windows.
* **IR / Gyro Sensitivity (%):** Adjust pointer and gyroscope scaling from `50%` to `200%` (default `100%`).
* **Pointer Smoothing (%):** Adjust low-pass smoothing on IR-to-Touch movement from `0%` (raw) to `85%` (default `35%`).

---

## Usage Guide & Practical Tips

1. **Sync to Player 1:** Ensure your Wii Remote + Nunchuk is synced to **Player 1 (LED 1)** and your Wii Sensor Bar is plugged into the console.
2. **Launch Your Game First:** Because `WiimoteToVPAD` starts **PAUSED** (and resets to **PAUSED** whenever you switch apps), navigate the Wii U Menu and pass any initial game boot/controller-check screens first.
3. **Activate In-Game:** Once on the title screen or in gameplay, press **`-` + `A`** on your Wii Remote. A toast notification (**`WiimoteToVPAD: ACTIVE (GamePad Mode)`**) confirms activation. *(Note: Lightweight `OSScreen`-based utilities like `DRC-Test` bypass GX2 rendering and will not display toast overlays, though hotkeys still take effect.)*
4. **Keep the Real GamePad Nearby:** Keep your physical Wii U GamePad powered on within wireless range during play so the Wii U OS does not trigger a system-level GamePad connection-lost warning.
5. **Pause for Menus:** Press **`-` + `A`** anytime to pause GamePad injection when navigating system menus or setting the Wii Remote down.

---

## Building from Source (Docker)

### Project Layout
```text
WiimoteToVPAD/
├── Dockerfile
├── Makefile
└── src/
    └── main.cpp
```

### Build Commands
1. **Build the `devkitPPC` + `WUPS` + `WUMS` Docker image once:**
   ```bash
   docker build --platform linux/amd64 -t wiimote-vpad-builder .
   ```
2. **Compile `WiimoteToVPAD.wps`:**
   ```bash
   docker run --rm --platform linux/amd64 -v "\${PWD}:/project" wiimote-vpad-builder make clean && docker run --rm --platform linux/amd64 -v "\${PWD}:/project" wiimote-vpad-builder make
   ```
