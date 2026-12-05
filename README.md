# WiimoteToVPAD

An Aroma plugin (`WiimoteToVPAD.wps`) for the Nintendo Wii U that maps a synced **Wii Remote + Nunchuk (and MotionPlus)** to the **Wii U GamePad (`VPAD`)**, allowing IR pointer-to-touchscreen aiming, MotionPlus/IR gyroscope emulation, and customizable button/analog stick mapping in GamePad-only or GamePad-enhanced games.

---

## Features

* **IR-to-Touchscreen Mode:** Maps the Wii Remote's IR pointer directly to Wii U GamePad touchscreen coordinates (`0–4095`), ideal for touch-aimed games like *Kid Icarus: Uprising* or Nintendo DS Virtual Console titles.
* **Gyro / IR Mode:** Maps Wii MotionPlus angular velocity and attitude (with an IR/accelerometer fallback for standard Wii Remotes) to the GamePad gyroscope for titles like *Star Fox Zero*.
* **Optional D-Pad to Right Stick:** Toggleable option (off by default) to route Wii Remote D-Pad directions to the GamePad's right analog stick (`vpad.rightStick`) instead of GamePad D-Pad buttons when a game expects right-stick camera/aiming.
* **Clean Touch-Release & Native Input Muting:** Explicitly clears GamePad touch state (`touched = 0`, `validity = 0`) when touch input is released or IR tracking is lost, mutes native `KPAD` inputs on `WPAD_CHAN_0` while active so games do not receive duplicate Wii Remote inputs, and suppresses `2` + D-Pad hotkey buttons on the trigger frame so unintended button presses do not leak through.
* **Interactive Button Remapping:** Remap all 12 configurable GamePad targets (`A`, `B`, `X`, `Y`, `L`, `R`, `ZL`, `ZR`, `L3`, `R3`, `+`, and `-`) in the Aroma config menu to Wii Remote or Nunchuk inputs (or `None (Unmapped)`), including multi-target mappings and `X` to clear.
* **Reset to Global Defaults:** Reset the current game's settings and button mappings back to global defaults directly from the Aroma config menu (`Reset Game to Global Defaults`).
* **Per-Game Configuration Profiles:** Automatically saves and loads settings per Title ID (`g_<titleId>_<setting>`), falling back to global defaults when launching a title for the first time.
* **Safe Startup State:** Starts **PAUSED** on boot and whenever switching applications so native Wii Remote navigation works out of the box until toggled active.

---

## Controls & Button Mapping

When **ACTIVE (GamePad Mode)**, inputs from Wii Remote Slot 1 (`WPAD_CHAN_0`) and its attached Nunchuk map to Wii U GamePad (`VPAD`) inputs as follows (default mappings shown below; all 12 configurable targets can be customized in the config menu):

| Wii Remote / Nunchuk Input | Wii U GamePad (`VPAD`) Output | Notes |
| :--- | :--- | :--- |
| **Wii Remote `A`** | **`A`** (`VPAD_BUTTON_A`) | Default primary action (configurable) |
| **Wii Remote `B`** | **`ZR`** (`VPAD_BUTTON_ZR`) + **Touch** | Default `ZR` (configurable); also holds touchscreen contact while IR is valid (when *Always-Touch* is OFF) |
| **Nunchuk `Z`** | **`ZL`** (`VPAD_BUTTON_ZL`) | Default left trigger (configurable) |
| **Nunchuk `C`** | **`L`** (`VPAD_BUTTON_L`) | Default left bumper (configurable) |
| **Wii Remote `+`** | **`B`** (`VPAD_BUTTON_B`) | Default secondary / cancel action (configurable) |
| **Wii Remote `-`** | **`Y`** (`VPAD_BUTTON_Y`) | Default face button (configurable) |
| **Wii Remote `1`** | **`+` (Start)** (`VPAD_BUTTON_PLUS`) | Default Pause / Start menu (configurable) |
| **Wii Remote `2`** | **`-` (Select)** (`VPAD_BUTTON_MINUS`) | Default `-` (configurable); also acts as the hotkey modifier |
| **Wii Remote `D-Pad`** | **GamePad `D-Pad`** *(or **Right Stick**)* | Maps to GamePad D-Pad by default, or `vpad.rightStick` when **D-Pad to Right Stick** is enabled (hotkey buttons suppressed on trigger frame) |
| **Wii Remote `Home`** | **`HOME`** (`VPAD_BUTTON_HOME`) | Handled by system HOME Menu |
| **Nunchuk Analog Stick** | **Left Stick** (`vpad.leftStick`) | Full 360° analog movement (`0.08` deadzone) |
| **Wii Remote IR Pointer** | **Touchscreen / Gyro** | Depends on active Aiming Mode |

---

## Hotkey Combos (`2 + D-Pad`)

Hold **`2`** on the Wii Remote and press a **D-Pad** direction to toggle plugin state or settings on the fly (with a 300 ms debounce, on-screen notification toasts, and trigger-frame button suppression):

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
* **D-Pad to Right Stick:** `On` / `Off` (default `Off`; routes Wiimote D-Pad to GamePad right stick instead of GamePad D-Pad)
* **IR / Gyro Sensitivity (%):** `50%` – `200%` (default `100%`)
* **Pointer Smoothing (%):** `0%` – `85%` (default `35%`)
* **Button Mapping:** Interactive capture for all 12 GamePad targets (`A`, `B`, `X`, `Y`, `L`, `R`, `ZL`, `ZR`, `L3`, `R3`, `+`, `-`), with `A` to capture a single Wiimote/Nunchuk button, `X` to clear to unmapped, and `B` to cancel
* **Reset Game to Global Defaults:** Reloads global defaults and applies them to the current game profile on single-press trigger

### How Per-Game Saving Works
* Settings and button mappings changed **while inside a game or app** are stored specifically for that title's 64-bit Title ID (`g_<titleId>_<setting>`) in `sd:/wiiu/environments/aroma/plugins/config/WiimoteToVPAD.json`.
* Settings changed **on the Wii U Menu** update your global defaults, which newly launched titles inherit before they are customized.
* **Reset Game to Global Defaults** replaces active per-game overrides with the global defaults and saves storage.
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
Build using the `wiimote-vpad-builder` Docker toolchain (`linux/amd64`):
```bash
docker run --rm --platform linux/amd64 -v "$(pwd):/project" -w /project wiimote-vpad-builder make clean && docker run --rm --platform linux/amd64 -v "$(pwd):/project" -w /project wiimote-vpad-builder make
```