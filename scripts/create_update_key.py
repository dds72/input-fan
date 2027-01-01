"""Generate a private signing key once. Only its public part goes into the firmware."""
import os
from pathlib import Path
from cryptography.hazmat.primitives import serialization as ser
from cryptography.hazmat.primitives.asymmetric import ec

os.umask(0o077)
folder = Path("build/ota-config")
folder.mkdir(parents=True, exist_ok=True)
path = Path(".keys/signing.pem")
path.parent.mkdir(exist_ok=True)
if not path.exists():
    if (folder / "UpdateKey.h").exists():
        raise SystemExit("Restore the missing signing.pem before rebuilding.")
    key = ec.generate_private_key(ec.SECP256R1())
    with path.open("xb") as f:
        f.write(key.private_bytes(ser.Encoding.PEM, ser.PrivateFormat.PKCS8, ser.NoEncryption()))
key = ser.load_pem_private_key(path.read_bytes(), password=None)
public = key.public_key().public_bytes(ser.Encoding.X962, ser.PublicFormat.UncompressedPoint)
assert len(public) == 65
header = "#pragma once\ninline constexpr std::array<uint8_t,65> UpdateKey{" + ", ".join(map(str,public)) + "};\n"
(folder / "UpdateKey.h").write_text(header)
