"""Upload the Input Fan application binary over authenticated BLE."""

import argparse
import asyncio
import hashlib
from cryptography.hazmat.primitives import hashes, serialization
from cryptography.hazmat.primitives.asymmetric import ec, utils
import struct
from pathlib import Path

from bleak import BleakClient, BleakScanner

UPDATE_SERVICE = "d8db21d0-7224-4f37-9f8d-4c19715386a0"
UPDATE_COMMAND = "d8db21d1-7224-4f37-9f8d-4c19715386a0"
UPDATE_DATA = "d8db21d2-7224-4f37-9f8d-4c19715386a0"
UPDATE_STATUS = "d8db21d3-7224-4f37-9f8d-4c19715386a0"
UPDATE_CHALLENGE = "d8db21d4-7224-4f37-9f8d-4c19715386a0"


async def find_device(target):
    advertisements = await BleakScanner.discover(timeout=8, return_adv=True)
    devices = [
        device for device, advertisement in advertisements.values()
        if target.lower() == device.address.lower()
        or target == (advertisement.local_name or device.name)
    ]
    if len(devices) != 1:
        raise RuntimeError(f"Expected one device matching {target!r}, found {len(devices)}")
    return devices[0]


async def read_status(client):
    return bytes(await client.read_gatt_char(UPDATE_STATUS)).decode("ascii")


async def expect_status(client, expected):
    actual = await read_status(client)
    if actual != expected:
        raise RuntimeError(f"ESP32 reported {actual}, expected {expected}")


async def start_update(client, image, key):
    challenge = bytes(await client.read_gatt_char(UPDATE_CHALLENGE))
    if len(challenge) != 16:
        raise RuntimeError("Invalid firmware update challenge")
    manifest = struct.pack("<I", len(image)) + hashlib.sha256(image).digest()
    signature = key.sign(challenge + manifest, ec.ECDSA(hashes.SHA256()))
    tag = b"".join(n.to_bytes(32, "big") for n in utils.decode_dss_signature(signature))
    await client.write_gatt_char(UPDATE_COMMAND, b"\x01" + manifest + tag, response=True)


async def upload(device, image, key):
    async with BleakClient(device, timeout=60) as client:
        if client.services.get_service(UPDATE_SERVICE) is None:
            raise RuntimeError("The ESP32 does not expose the firmware update service")

        print("Connected. Authenticating the firmware image.", flush=True)
        await start_update(client, image, key)

        completed = False
        try:
            await expect_status(client, "RX:0")
            packet_size = max(16, min(480, client.mtu_size - 7))
            next_progress = 65536
            for offset in range(0, len(image), packet_size):
                packet = struct.pack("<I", offset) + image[offset:offset + packet_size]
                await client.write_gatt_char(UPDATE_DATA, packet, response=True)
                received = min(offset + packet_size, len(image))
                if received >= next_progress or received == len(image):
                    await expect_status(client, f"RX:{received}")
                    print(f"{received}/{len(image)} bytes", flush=True)
                    next_progress = received + 65536

            await client.write_gatt_char(UPDATE_COMMAND, b"\x02", response=True)
            await expect_status(client, "DONE")
            completed = True
            print("Firmware image validated. The ESP32 will restart.", flush=True)
        finally:
            if not completed and client.is_connected:
                try:
                    await client.write_gatt_char(UPDATE_COMMAND, b"\x03", response=True)
                except Exception:
                    # An interrupted BLE link also cancels an incomplete upload.
                    pass


async def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("binary", type=Path, help="Arduino sketch application .ino.bin")
    parser.add_argument("--device", default="Input Fan", help="BLE device name or address")
    parser.add_argument("--key", type=Path, default=Path(".keys/signing.pem"), help="Local firmware update key")
    args = parser.parse_args()
    image = args.binary.read_bytes()
    if not image or image[0] != 0xE9:
        parser.error("Choose the compiled ESP32 application binary")
    if len(image) < 24 or image[12:14] != b"\x05\x00" or len(image) > 0x1F0000:
        parser.error("Expected an ESP32-C3 application that fits the OTA slot")
    key = serialization.load_pem_private_key(args.key.read_bytes(), password=None)
    device = await find_device(args.device)
    await upload(device, image, key)


if __name__ == "__main__":
    asyncio.run(main())
