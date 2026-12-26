"""Exercise Manager's pinned packager up to its signature request, without a key."""
import hashlib
from pathlib import Path
import runpy
import struct
import subprocess
import sys
from unittest.mock import patch

from package_policy import manifest_fields


class Checked(Exception):
    pass


def main():
    kind, seq, tool, *args = sys.argv[1:]
    payload = Path(args[-1])
    output = Path(args[args.index("--output") + 1])
    run = subprocess.run

    def inspect(command, *positional, **kwargs):
        if command[:4] != ["openssl", "dgst", "-sha256", "-sign"]:
            return run(command, *positional, **kwargs)
        request = kwargs["input"]
        magic, length, signature, size = struct.unpack(">8sIIQ", request[:24])
        if (magic != b"NBTMGR2\n" or length != len(request)-24 or signature != 384 or not size):
            raise ValueError("Unexpected package header")
        fields = manifest_fields(request[24:], kind, seq)
        if fields["sha256"] != hashlib.sha256(payload.read_bytes()).hexdigest():
            raise ValueError("Payload changed during packaging")
        print("Checked", fields["app"], fields["version"], fields["bridge-uses"],
              *([fields["bridge-diag"]] if "bridge-diag" in fields else []), "without signing")
        raise Checked

    sys.path.insert(0, str(Path(tool).parent))
    sys.argv = [tool, "--key", "/dev/null", *args]
    try:
        with patch.object(subprocess, "run", inspect):
            runpy.run_path(tool, run_name="__main__")
    except Checked:
        if not output.exists():
            return
    sys.exit("Expected to stop before signing")


if __name__ == "__main__":
    main()
