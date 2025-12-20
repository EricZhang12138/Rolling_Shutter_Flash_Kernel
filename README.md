# Rolling Shutter LED Sync for Radxa Rock 5C

This project implements a kernel-level synchronized LED flash controller for a rolling shutter camera system on the Radxa Rock 5C. It uses hardware PWM and high-resolution timers to synchronize distinct LED banks (Red/IR in North/East/South/West configurations) with the camera's XVS (vertical sync) signal.

## 📂 Project Structure

* **`rolling_shutter.c`**: The main kernel driver. Listens for XVS triggers and fires the LED sequence.
* **`rs-pwm-overlay.dts`**: Device Tree Overlay to enable PWM hardware and map pins on the Rock 5C.
* **`xvs_sim.c`**: Testing tool. Generates a 30Hz simulated XVS signal on Pin 15.
* **`led_receiver.c`**: Debug tool. Listens on Pin 13 to verify exact LED flash timing.
* **`Makefile`**: Script to compile all kernel modules.

---

## 🔌 Wiring Guide (Radxa Rock 5C)

**⚠️ Critical:** Connect your hardware exactly as shown below. The code uses specific GPIO numbers that correspond to these physical pins.

### 1. Control Signals (GPIO)

| Function | Direction | Physical Pin | GPIO Number | Note |
| :--- | :--- | :--- | :--- | :--- |
| **XVS Trigger** | **Input** | **Pin 22** | **45** | Connect Camera XVS here |
| **720/850 Sel** | Output | **Pin 40** | **137** | 0 = 850nm, 1 = 720nm |
| **Bank North** | Output | **Pin 35** | **128** | Active High |
| **Bank East** | Output | **Pin 33** | **44** | Active High |
| **Bank South** | Output | **Pin 31** | **41** | Active High |
| **Bank West** | Output | **Pin 29** | **42** | Active High |

### 2. PWM Intensity Control

| LED Type | Physical Pin | Hardware Channel | Driver Name |
| :--- | :--- | :--- | :--- |
| **IR LED** | **Pin 24** | PWM1_M2 | `pwm_ir` |
| **Red LED** | **Pin 27** | PWM6_M0 | `pwm_red` |
| **Vein LED** | **Pin 5** | PWM14_M2 | `pwm_vein` |

### 3. Simulation / Debugging (Optional)

| Function | Physical Pin | Description |
| :--- | :--- | :--- |
| **Sim Output** | **Pin 15** | Output of `xvs_sim.ko`. Bridge to Pin 22 to test. |
| **Sniffer In** | **Pin 13** | Input for `led_receiver.ko`. Connect to an LED Pin to verify timing. |

---

## 🛠️ Installation & Setup

### Step 1: Install the Device Tree Overlay
You must perform this step once to enable the PWM pins.

1.  **Compile the Overlay:**
    ```bash
    dtc -I dts -O dtb -o rs-pwm-overlay.dtbo rs-pwm-overlay.dts
    ```

2.  **Install (Method A - Temporary/Testing):**
    ```bash
    sudo mkdir -p /sys/kernel/config/device-tree/overlays/rs_pwm
    sudo cp rs-pwm-overlay.dtbo /sys/kernel/config/device-tree/overlays/rs_pwm/dtbo
    ```

3.  **Install (Method B - Permanent):**
    * Copy `rs-pwm-overlay.dtbo` to `/boot/dtb/overlay/` (or your distro's overlay folder).
    * Add `rs-pwm-overlay` to the `overlays=` line in `/boot/uEnv.txt`.
    * **Reboot.**

### Step 2: Build the Drivers
Run the makefile to compile the C code into kernel modules (`.ko` files).

```bash
make
