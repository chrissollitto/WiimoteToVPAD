# WiimoteToVPAD

An Aroma plugin (`WiimoteToVPAD.wps`) for the Nintendo Wii U that maps a synced **Wii Remote + Nunchuk (and MotionPlus)** to the **Wii U GamePad (`VPAD`)**, allowing IR pointer-to-touchscreen aiming, MotionPlus/IR gyroscope emulation, and full button/analog stick mapping in GamePad-only or GamePad-enhanced games.

---

## Features

* **IR-to-Touchscreen Mode:** Maps the Wii Remote's IR pointer directly to Wii U GamePad touchscreen coordinates (`0–4095`), ideal for touch-aimed games like *Kid Icarus: Uprising* or Nintendo DS Virtual Console titles.
* **Gyro / IR Mode:** Maps Wii MotionPlus angular velocity and attitude (with an IR/accelerometer fallback for standard Wii Remotes) to the GamePad gyroscope for titles like *Star Fox Zero*.
* **Clean Touch-Release & Native Input Muting:** Explicitly clears GamePad touch state (`touched = 0`, `validity = 0`) when touch input is released or IR tracking is lost, and mutes native `KPAD` inputs on `WPAD_CHAN_0` while active so games do not receive duplicate Wii Remote inputs.
* **Per-Game Configuration Profiles:** Automatically saves and loads settings per Title ID (`g_<titleId>_<setting>`), falling back to global defaults when launching a title for the first time.
* **Safe Startup State:** Starts **PAUSED** on boot and whenever switching applications so native Wii Remote navigation works out of the box until toggled active.

---

## Controls & Button Mapping

When **ACTIVE (GamePad Mode)**, inputs from Wii Remote Slot 1 (`WPAD_CHAN_0`) and its attached Nunchuk map to Wii U GamePad (`VPAD`) inputs as follows:

| Wii Remote / Nunchuk Input | Wii U GamePad (`VPAD`) Output | Notes |
| :--- | :--- | :--- |
| **Wii Remote `A`** | **`A`** (`VPAD_BUTTON_A`) | Primary action |
| **Wii Remote `B`** | **`ZR`** (`VPAD_BUTTON_ZR`) + **Touch** | Also holds touchscreen contact while IR is valid (when *Always-Touch* is OFF) |
| **Nunchuk `Z`** | **`ZL`** (`VPAD_BUTTON_ZL`) | Left trigger |
| **Nunchuk `C`** | **`L`** (`VPAD_BUTTON_L`) | Left bumper |
| **Wii Remote `+`** | **`B`** (`VPAD_BUTTON_B`) | Secondary / cancel action |
| **Wii Remote `-`** | **`Y`** (`VPAD_BUTTON_Y`) | Face button |
| **Wii Remote `1`** | **`+` (Start)** (`VPAD_BUTTON_PLUS`) | Pause / Start menu |
| **Wii Remote `2`** | **`-` (Select)** (`VPAD_BUTTON_MINUS`) | Also acts as the hotkey modifier |
| **Wii Remote `D-Pad`** | **GamePad `D-Pad`** | Up / Down / Left / Right |
| **Wii Remote `Home`** | **`HOME`** (`VPAD_BUTTON_HOME`) | Handled by system HOME Menu |
| **Nunchuk Analog Stick** | **Left Stick** (`vpad.leftStick`) | Full 360° analog movement (`0.08` deadzone) |
| **Wii Remote IR Pointer** | **Touchscreen / Gyro** | Depends on active Aiming Mode |

---

## Hotkey Combos (`2 + D-Pad`)

Hold **`2`** on the Wii Remote and press a **D-Pad** direction to toggle plugin state or settings on the fly (with a 300 ms debounce and on-screen notification toasts):

| Combo | Action | Description |
| :--- | :--- | :--- |
| **`2` + `D-Pad Up`** | **Activate / Pause Plugin** | Toggles between **ACTIVE (GamePad Mode)** and **PAUSED (Native Wiimote)** |
| **`2` + `D-Pad Right`** | **Switch Aiming Mode** | Toggles between **IR-to-Touch** (*Kid Icarus* / DS) and **Gyro / IR** (*Star Fox Zero*) |
| **`2` + `D-Pad Down`** | **Toggle Always-Touch** | Continuously touches the screen with the IR pointer without holding `B` |
| **`2` + `D-Pad Left`** | **Toggle 4:3 DS Bounds** | Restricts horizontal touch mapping to centered 4:3 bounds for DS Virtual Console games |

---

## Aroma Config Menu & Per-Game Profiles

Open the Aroma Plugin Config Menu (`L + D-Pad Down + Minus` on GamePad, or via the Aroma menu) and select **WiimoteToVPAD** to adjust:

* **Aiming Mode:** `IR-to-Touch (Kid Icarus / DS)` or `Gyro / IR (Star Fox Zero)`
* **Always-Touch (No Hold B):** `On` / `Off`
* **4:3 DS Screen Bounds:** `On` (centered `1536` half-width) / `Off` (fullscreen `2048` half-width)
* **IR / Gyro Sensitivity (%):** `50%` – `200%` (default `100%`)
* **Pointer Smoothing (%):** `0%` – `85%` (default `35%`)

### How Per-Game Saving Works
* Settings changed **while inside a game or app** are stored specifically for that title's 64-bit Title ID (`g_<titleId>_<setting>`) in `sd:/wiiu/environments/aroma/plugins/config/WiimoteToVPAD.json`.
* Settings changed **on the Wii U Menu** update your global defaults, which newly launched titles inherit before they are customized.
* The plugin always resets to **PAUSED** when exiting or switching applications.

---

## Installation & Building

### Installation
1. Copy `WiimoteToVPAD.wps` to your Wii U SD card at:
   ```text
   sd:/wiiu/environments/aroma/plugins/WiimoteToVPAD.wps
   ```
2. Boot into **Aroma**, sync a Wii Remote (and optional Nunchuk / MotionPlus) as Player 1, launch a game, and press **`2` + `D-Pad Up`** to activate GamePad mode.

### Building from Source
Build using the official `wut` / `wups` Docker toolchain:
```bash
docker run --rm -v "$(pwd):/project" -w /project wiiuenv/devkitppc:latest make
```