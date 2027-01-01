# Control Input Fan over Bluetooth

Connect to **Input Fan** in a Bluetooth Low Energy (BLE) app. No PIN or pairing is required. Only one device can control the fan at a time. Anyone nearby can connect when it is available.

**Keep the connection open while the fan runs.** The controller requests OFF when it detects a disconnect. To stop deliberately, send `SPEED:0` before disconnecting.

> **First use** — This fan previously started unexpectedly. Keep mains disconnected until an electrician has checked the cause, motor compatibility and safe startup. On USB alone you can check status and OFF. The three speed presets have not been tested on the motor. Bluetooth OFF leaves mains present.

## From a phone

1. Open **nRF Connect** or **LightBlue**, scan and connect to **Input Fan**.
2. Open the Nordic UART service starting with `6e400001`.
3. Enable notifications on **TX** (`6e400003`). Choose a text display if available.
4. On **RX** (`6e400002`), choose **Write with response** and **ASCII** or **UTF-8**. Send `STATUS`. An idle controller replies `SPEED:0 TARGET:0`.
5. Send one command at a time using the same RX characteristic. Use uppercase with no spaces. A trailing newline is optional.

| Action | Text to send | Hex if the app only accepts bytes |
|---|---|---|
| Stop | `SPEED:0` | `53 50 45 45 44 3A 30` |
| Low | `SPEED:1` | `53 50 45 45 44 3A 31` |
| Medium | `SPEED:2` | `53 50 45 45 44 3A 32` |
| High | `SPEED:3` | `53 50 45 45 44 3A 33` |
| Check status | `STATUS` | `53 54 41 54 55 53` |

## From this Mac

Disconnect the phone first. Run these commands in Terminal.

```sh
cd ~/repo/input-fan
build/venv/bin/python scripts/control.py
```

The controller asks for status on connection. Type a key and press Return. Keep Terminal open.

| Key | Action |
|---|---|
| `0` | Stop and stay connected |
| `1`, `2`, `3` | Low, medium, high |
| `s` | Show status |
| `q` | Send OFF and quit |

## Read the response

`SPEED` is the output preset commanded by the controller. `TARGET` is the requested preset. The fan has no RPM sensor. Starting from OFF uses high for two seconds. For example, requesting low gives `SPEED:3 TARGET:1` followed by `SPEED:1 TARGET:1`.

| Symptom | What to do |
|---|---|
| `ERR NO ZC` | No stable 50 Hz zero-cross signal. Expected on USB alone. The start request was discarded. If unexpected, isolate mains and have the Z-C connection checked. |
| `ERR COMMAND` | Check uppercase text, the colon and the app’s encoding. |
| `ERR BUSY` | Wait for any update to finish, then send `STATUS`. Send commands individually. |
| Device missing | Disconnect other clients, check Bluetooth permissions and rescan. |
| Fan runs while status says OFF, stalls or hums | Disconnect mains with the physical isolator and have the installation checked. |

## BLE reference

| Role | UUID | Operation |
|---|---|---|
| Nordic UART service | `6e400001-b5a3-f393-e0a9-e50e24dcca9e` | Discover |
| RX commands | `6e400002-b5a3-f393-e0a9-e50e24dcca9e` | Write with response |
| TX status | `6e400003-b5a3-f393-e0a9-e50e24dcca9e` | Read or subscribe |

A successful BLE write confirms delivery. Check the TX notification for the command result. Reading TX returns current state. Only [firmware updates](README.md#build-and-update) require the private signing key.
