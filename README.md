# Input Fan

[Fan control guide for phone and Mac](FAN-CONTROL.md)

ESP32-C3 firmware for the [Almaz 125 and two-channel dimmer](Zernberg-Almaz-125-parts.md). See the [wiring diagram](wiring.pdf). The controller uses GPIO4 for Z-C and GPIO5 for D1. Channel 2 stays unused.

## Before using mains

The fan previously started unexpectedly. Keep mains isolated until a qualified electrician verifies the wiring, isolation, protection, motor compatibility, and that D1 stays inactive during reset, loss of controller power and boot. Firmware can only hold GPIO5 low after setup begins. A shorted TRIAC or bypassed dimmer can run the motor independently of software. Use a physical disconnect for servicing.

The timer assumes a rising zero-cross pulse every 10 ms (50 Hz) and an active-high trigger. The provisional trigger windows after each rising edge are 3.5–3.8 ms for low, 3.0–3.3 ms for medium and 0.6–2.7 ms for high (including startup). High uses a longer pulse to allow for lagging motor current. Medium was moved 0.6 ms later to help distinguish it from high. See [ST AN441](https://www.st.com/resource/en/application_note/an441-inductive-load-control-with-ac-switches-stmicroelectronics.pdf). Actual RPM has not been measured on this motor. Verify trigger timing under BLE traffic, motor starting, current and temperature before regular use. There is no RPM, stall or temperature feedback. Stop on humming, stalling or overheating.

## Control from a phone

In LightBlue or nRF Connect, connect to **Input Fan** without pairing. Any nearby BLE client can take control while disconnected. Only one controller is accepted at a time.

* Nordic UART service `6e400001-b5a3-f393-e0a9-e50e24dcca9e`
* Write one ASCII command **with response** to `6e400002-b5a3-f393-e0a9-e50e24dcca9e`.
* Read or subscribe to notifications on `6e400003-b5a3-f393-e0a9-e50e24dcca9e`.

| Command | Result |
|---|---|
| `STATUS` | Read commanded output and target, e.g. `SPEED:0 TARGET:0` |
| `SPEED:0` | Stop immediately and cancel queued changes |
| `SPEED:1` | Low preset |
| `SPEED:2` | Medium preset |
| `SPEED:3` | High preset |

Starting from OFF requests high for two seconds. Disconnect detection, synchronization loss and accepted updates clear the output. Six consecutive valid half-cycle intervals are required before a start command. Without them the command returns `ERR NO ZC` and is discarded. This is expected on USB alone. Commands do not persist across resets. Status describes controller commands, not measured fan movement.

## Build and update

Use Arduino CLI with Arduino-ESP32 4.0.0, a C++17 host compiler, Python and uv. Run from this directory. The local toolchain is under build/data. To install on a new machine run the first four commands. Protect the original signing key before moving or cleaning the build directory.

```sh
uv venv build/venv
uv pip install --python build/venv/bin/python cryptography bleak pyserial
sh scripts/arduino.sh core update-index
sh scripts/arduino.sh core install esp32:esp32@4.0.0
sh scripts/build.sh
```

For initial USB installation, disconnect mains and external DC, use USB power alone, and confirm the device port first.

```sh
sh scripts/arduino.sh board list
sh scripts/arduino.sh upload --fqbn esp32:esp32:esp32c3:CDCOnBoot=cdc,FlashMode=dio,PartitionScheme=no_fs --port /dev/cu.usbmodem31401 --input-dir build/c3 firmware/InputFan
build/venv/bin/python scripts/check_ble.py
```

Future updates require the **private key** in `.keys/signing.pem`. Keep a secure backup outside the project. Losing it requires a new USB installation. Only the public key is compiled into the C3. The updater signs a fresh challenge, size and SHA-256 digest using ECDSA P-256. The device verifies authorization before starting a transfer and checks the received image digest before switching boot slots. This authenticates BLE updates. BLE traffic is unencrypted and physical USB access remains unrestricted.

Disconnect the phone, build the new firmware with the same key and run on this Mac with Bluetooth enabled.

```sh
build/venv/bin/python scripts/upload_ble.py build/c3/InputFan.ino.bin
```

The Python uploader and BLE service are adapted from the local Trainer Fan project. Input Fan uses its own key and update signature format. Do not mix the two firmware images.
