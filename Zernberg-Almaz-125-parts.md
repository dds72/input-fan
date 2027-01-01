# Zernberg Almaz 125 · Bluetooth fan controller

Parts for one fan with electronic speed control from a phone via Bluetooth LE. The ESP32-C3 will control a dimmer using one channel. The Ballu project's three-speed relay board is excluded.

## Main parts

| Qty | Part | Selection and link |
|---:|---|---|
| 1 | [Zernberg Almaz 125](https://zernberg.ru/catalog/almaz/) | Existing 125 mm fan, 17 W, 0.085 A. Standard model, not the Extra. |
| 1 | [ESP32-C3 SuperMini Plus V2.0](https://aliexpress.ru/item/1005012442113869.html?sku_id=12000058411516718) | Red board with Bluetooth LE. Confirm the selected variant has the antenna socket and fitted headers if needed. |
| 1 | [RobotDyn MOD-DIMMER-5A-2L](https://aliexpress.ru/item/32972336897.html?sku_id=12000016908124674) | [User-selected dimmer](https://ali.click/av44w1d), SKU 12000016908124674. Physical board marked 8 A per channel. Motor compatibility remains open. |

**Before using the dimmer**, confirm that the selected board supports phase-angle control of this motor at 17 W and 85 mA, including reliable starting at the intended minimum setting. The existing manual regulator worked, but the new board's minimum load remains unknown. The [four-channel alternative](https://aliexpress.ru/item/32975095882.html?sku_id=12000025588184506) is unnecessary for one fan.

## Internal power supply — choose one

The 5 V supply powers the controller electronics. The fan retains its AC supply. No separate IEC inlet is planned.

| Qty | Option | Installation accessories |
|---:|---|---|
| 1 | [Mean Well RS-15-5 on Ozon](https://www.ozon.ru/product/2153075719/) · 5 V, 3 A | Recommended for simpler installation. Two M3 mounting screws sized to the mounting plate and permitted thread depth, terminal cover and protective earth connection. [Manufacturer drawing](https://www.meanwell.com/Upload/PDF/RS-15/RS-15-SPEC.PDF) |
| 1 | [EPS-15-5 on AliExpress](https://aliexpress.ru/item/1005011964019809.html?sku_id=12000057158180290) · advertised 5 V, 3 A | Open-frame option you selected. Brand and connector layout are unverified. Confirm the exact board before ordering the accessories below. |

### Only for a board matching the [Mean Well EPS-15-5 drawing](https://www.meanwell.com/Upload/PDF/EPS-15/EPS-15-SPEC.PDF)

- [ ] 1 × JST-VH VHR-3N input harness, 3.96 mm pitch, mains-rated, center position empty
- [ ] 1 × JST-VH VHR-2N output harness, 3.96 mm pitch
- [ ] 4 × SVH-21T-P1.1 contacts and a compatible crimp tool if assembling both harnesses yourself
- [ ] 4 × mounting supports with M3 hardware, including a protective earth connection at M1
- [ ] Insulating guard for the exposed power supply board

## Shared accessories

Check what you already have from the Ballu build before ordering.

- [ ] 1 × plastic electrical enclosure with mounting plate. [IEK 300 × 200 × 130 mm](https://www.ozon.ru/product/1451555356/) is a roomy candidate.
- [ ] 5 V and GND leads for standalone power, plus a USB data cable for programming
- [ ] 4 × [female-to-female Dupont leads](https://www.ozon.ru/product/2805862438/) for bench testing if both boards have male headers
- [ ] Secure low-voltage connectors and board mounts matching the actual PCB holes
- [ ] Cable glands with strain relief sized to each cable, plus a partition and terminal guards
- [ ] Mains-rated wire, distribution connectors and circuit protection sized for the final assembly
- [ ] Optional 2.4 GHz, 50 Ω antenna with U.FL/IPEX-1 plug. Check the antenna selector on the board revision before fitting.

## Proposed wiring

[Printable PDF](wiring.pdf) · [Editable SVG](wiring.svg)

![Mains and low-voltage wiring for one Almaz 125](wiring.svg)

**Hold mains commissioning until the hardware is verified.** The [Almaz 125 product page](https://zernberg.ru/product/ventilyator-almaz-125/) mentions electronic control but does not establish compatibility with this TRIAC board. Confirm phase-angle operation with Zernberg and the minimum inductive load with RobotDyn.

The physical board (photo 1) is marked **3.3 V / 5 V logic, AC 400 V, 8 A per channel**. These markings do not specify a minimum motor load or establish an operating voltage for the fan. Use the fan nameplate voltage.

**Mains connector · photo 3** — Component side facing you, screw terminals at the bottom. Read left to right. The schematic groups wires by function. The connector strip below it shows physical order.

| Position | Terminal | Connection |
|---|---|---|
| 1 · blue | L-2 | Leave empty. Treat as live. |
| 2 · blue | L-1 | Controlled line to fan L |
| 3 · green | AC-L | Protected incoming line, shared with power supply L |
| 4 · green | AC-N | Supply neutral, shared with fan N and power supply N at a distribution connector |

The supply and dimmer take power in parallel after the disconnect and protection. Only the fan line goes through CH1. Remove the old regulator from this circuit. Follow the fan's earth marking and bond any exposed conductive parts requiring PE. Bluetooth OFF leaves mains present. Isolate and verify dead before opening or programming.

| Supply | Line / neutral | Protective earth | ESP32-C3 power pins |
|---|---|---|---|
| RS-15-5 | L / N | Earth terminal | +V to 5V, −V to GND |
| [EPS-15-5 matching the manufacturer drawing, p. 2](https://www.meanwell.com/Upload/PDF/EPS-15/EPS-15-spec.pdf#page=2) | CN1 pin 3 / pin 1, position 2 empty | M1 | CN2 pin 1 to 5V, pin 2 to GND |

Use the header only if your exact board supports 5V input. External −V, ESP32 GND and dimmer logic GND share a common return. Verify polarity and 5 V before plugging in the board. Disconnect the power lead before connecting a computer. Keep the ESP32 and USB accessible only on the verified isolated side.

**Logic header · photo 2** — Rotate the board 180° from photo 3 so the header is at the bottom. Read the dimmer column from top to bottom for physical left-to-right order. Use 3.3 V logic with the ESP32-C3.

| ESP32-C3 | Dimmer logic | Function |
|---|---|---|
| 3V3 | VCC | Check available 3.3 V regulator current |
| GND | GND | Logic return |
| GPIO4 input | Z-C | Zero-cross interrupt, 3.3 V maximum signal level |
| GPIO5 output | D1 | Trigger timed from each zero crossing |
| — | D2 | Unused channel 2 control |

These are proposed [C3 GPIO assignments](https://docs.espressif.com/projects/esp-idf/en/v5.4/esp32c3/api-reference/peripherals/gpio.html). Confirm the SuperMini revision exposes both pins and leaves them free. Verify the module holds both channels inactive during reset and the unused D2 input stays inactive per its documentation. Leave the CH2 load disconnected.

## Integration notes

- GPIO25 and GPIO26 do not exist on the C3. The [ESP32 library guide](https://www.rbdimmer.com/docs/universal-library-for-esp32) lists C3 support, while [RBdimmer's timing advisory](https://www.rbdimmer.com/blog/faq-9/esp32-s2c3h2-ac-dimmer-doesnt-work-on-single-core-esp32-18) warns about single-core operation with Wi-Fi. Verify timing with BLE connected, reconnecting and receiving commands before relying on direct triggering.
- Default to OFF at boot and inhibit firing on loss of zero-cross synchronization. After compatibility approval, have the installer verify full-speed starting, repeated restarts and sustained operation at the lowest allowed speed. Stop for stalling, abnormal noise or overheating. Enforce the tested minimum in firmware.
- Have an electrician verify the mains installation, isolation, protective earth and motor compatibility before powering the assembled unit.
- Product links record the shortlist. Prices, stock and delivery can change.
