"""Check the signed NBTMGR2 envelope and exact local module and presentation assets."""
import hashlib
import io
from pathlib import Path
import struct
import subprocess
import sys
import tarfile
import tempfile


def check(ok, message):
    if not ok:
        sys.exit(message)


def digest(data):
    return hashlib.sha256(data).hexdigest()


def decompress(data):
    return subprocess.run(["zstd", "-qd", "-c"], input=data, capture_output=True, check=True).stdout


package, public, module, icon, sequence = sys.argv[1:]
data = Path(package).read_bytes()
magic, length, siglen, size = struct.unpack(">8sIIQ", data[:24])
check(magic == b'NBTMGR2\n' and siglen == 384 and length <= 2048, "Unexpected header")
end = 24 + length
signed = data[:end]
payload = data[end+siglen:]
check(len(payload) == size, "Wrong stored length")
with tempfile.TemporaryDirectory() as tmp:
    signature = Path(tmp) / "signature"
    signature.write_bytes(data[end:end+siglen])
    subprocess.run(["openssl", "dgst", "-sha256", "-verify", public, "-signature", str(signature)],
                   input=signed, check=True)
fields = dict(line.split("=", 1) for line in signed[24:].decode("ascii").splitlines())
check(fields["app"] == "suprapro" and fields["compat"] == "suprapro-evo-1"
      and fields["sequence"] == sequence and fields["platform"] == "qnx6.5-armv7le",
      "Unexpected identity, sequence or platform")
check({k: v for k, v in fields.items() if k.startswith("bridge")} ==
      {"bridge": "1.7", "bridge-uses": "show,runner,controller", "bridge-optional": ""}, "Unexpected bridge permissions")
check(len(payload) == int(fields["stored_size"]) and digest(payload) == fields["stored_sha256"],
      "Wrong stored digest")
split = int(fields["executable_stored"])
binary, assets = decompress(payload[:split]), decompress(payload[split:])
check(binary == Path(module).read_bytes() and digest(binary) == fields["sha256"]
      and len(binary) == int(fields["size"]), "Module differs from local build")
check(len(assets) == int(fields["assets_size"]) and digest(assets) == fields["assets_sha256"],
      "Assets differ from signed manifest")
with tarfile.open(fileobj=io.BytesIO(assets), mode="r:") as archive:
    check(archive.extractfile("nbt/name.txt").read().strip() == b"SupraPro", "Invalid name")
    check(archive.extractfile("nbt/icon.png").read() == Path(icon).read_bytes(), "Invalid icon")
    check("licenses/OFL.txt" in archive.getnames(), "Missing font licence")
print("Verified SupraPro module, launcher assets and display-only permissions")
print("SHA-256", digest(data))
