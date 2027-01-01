"""Interactive BLE controller for Input Fan. Keep the session open while running."""
import asyncio
from bleak import BleakClient, BleakScanner

COMMAND = "6e400002-b5a3-f393-e0a9-e50e24dcca9e"
STATUS = "6e400003-b5a3-f393-e0a9-e50e24dcca9e"


async def control(client):
    def report(_, value):
        print("\n" + bytes(value).decode("ascii", errors="replace").strip(), flush=True)

    async def send(command):
        await client.write_gatt_char(COMMAND, command.encode("ascii"), response=True)

    await client.start_notify(STATUS, report)
    try:
        print("0 off | 1 low | 2 medium | 3 high | s status | q off and quit")
        await send("STATUS")
        while client.is_connected:
            try:
                entry = (await asyncio.to_thread(input)).strip().lower()
            except EOFError:
                break
            if entry == "q":
                break
            if entry in ("0", "1", "2", "3"):
                await send("SPEED:" + entry)
            elif entry == "s":
                await send("STATUS")
            else:
                print("Enter 0, 1, 2, 3, s or q.")
    finally:
        if client.is_connected:
            await send("SPEED:0")


async def main():
    print("Looking for Input Fan…")
    devices = await BleakScanner.discover(timeout=8, return_adv=True)
    matches = [d for d, ad in devices.values() if (ad.local_name or d.name) == "Input Fan"]
    if len(matches) != 1:
        raise SystemExit(f"Found {len(matches)} devices named Input Fan. Expected exactly one.")
    async with BleakClient(matches[0], disconnected_callback=lambda _: print("Disconnected.")) as client:
        await control(client)


if __name__ == "__main__":
    asyncio.run(main())
