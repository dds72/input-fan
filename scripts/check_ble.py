"""USB-only bench test. Disconnect all mains and leave the dimmer unpowered."""
import asyncio
from pathlib import Path
from cryptography.hazmat.primitives import serialization
from cryptography.hazmat.primitives.asymmetric import ec
from upload_ble import (BleakClient, find_device, expect_status, start_update, UPDATE_COMMAND)

COMMAND = "6e400002-b5a3-f393-e0a9-e50e24dcca9e"
STATUS = "6e400003-b5a3-f393-e0a9-e50e24dcca9e"


async def main():
    device = await find_device("Input Fan")
    async with BleakClient(device, timeout=30) as client:
        messages = asyncio.Queue()
        await client.start_notify(STATUS, lambda _, msg: messages.put_nowait(bytes(msg).strip()))
        for cmd, expected in [(b"STATUS", b"SPEED:0 TARGET:0"), (b"SPEED:0", b"SPEED:0 TARGET:0"),
                              (b"BAD", b"ERR COMMAND")]:
            await client.write_gatt_char(COMMAND, cmd, response=True)
            actual = await asyncio.wait_for(messages.get(), 4)
            assert actual == expected, actual
            print(cmd, actual)
        await client.stop_notify(STATUS)
        image = Path("build/c3/InputFan.ino.bin").read_bytes()
        await start_update(client, image, ec.generate_private_key(ec.SECP256R1()))
        await expect_status(client, "ERR:AUTH")
        print("Rejected untrusted update")
        key = serialization.load_pem_private_key(Path(".keys/signing.pem").read_bytes(), None)
        await start_update(client, image, key)
        await expect_status(client, "RX:0")
        await client.write_gatt_char(UPDATE_COMMAND, bytes([3]), response=True)
        await expect_status(client, "IDLE")
        print("Authorized local key and cancelled before writing data")


if __name__ == "__main__":
    asyncio.run(main())
