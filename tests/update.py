"""Check the exact signature format sent by the BLE client."""
import asyncio
import hashlib
from pathlib import Path
import struct
import sys
from cryptography.hazmat.primitives import serialization, hashes
from cryptography.hazmat.primitives.asymmetric import ec, utils
sys.path.insert(0, "scripts")
from upload_ble import start_update, UPDATE_CHALLENGE, UPDATE_COMMAND


class Client:
    async def read_gatt_char(self, uuid):
        assert uuid == UPDATE_CHALLENGE
        return bytes(range(16))

    async def write_gatt_char(self, uuid, payload, response):
        assert uuid == UPDATE_COMMAND and response
        assert payload[:5] == b"\x01" + struct.pack("<I", len(image))
        assert payload[5:37] == hashlib.sha256(image).digest()
        assert len(payload) == 101
        signature = utils.encode_dss_signature(int.from_bytes(payload[37:69], "big"),
                                               int.from_bytes(payload[69:], "big"))
        header = Path("build/ota-config/UpdateKey.h").read_text()
        raw = bytes(map(int, header.split("{")[1].split("}")[0].split(",")))
        public = ec.EllipticCurvePublicKey.from_encoded_point(ec.SECP256R1(), raw)
        public.verify(signature, bytes(range(16)) + payload[1:37], ec.ECDSA(hashes.SHA256()))


image = b"example firmware"
key = serialization.load_pem_private_key(Path(".keys/signing.pem").read_bytes(), None)
asyncio.run(start_update(Client(), image, key))
print("PASS signed manifest verified against firmware public key")
