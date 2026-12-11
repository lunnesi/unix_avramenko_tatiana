from pathlib import Path
import sys

DEVICE = Path("/dev/zeroblk")
BYTES_TO_READ = 4096


def main() -> int:
    if not DEVICE.exists():
        print(f"ERROR: {DEVICE} does not exist. Is the module loaded?")
        return 1

    try:
        with DEVICE.open("rb", buffering=0) as device:
            data = device.read(BYTES_TO_READ)
    except OSError as error:
        print(f"ERROR: cannot read {DEVICE}: {error}")
        return 1

    if len(data) != BYTES_TO_READ:
        print(f"ERROR: expected {BYTES_TO_READ} bytes, received {len(data)}")
        return 1

    if any(data):
        print("FAIL: the device returned non-zero bytes")
        return 1

    print(f"OK: read {len(data)} bytes; all bytes are zero")
    return 0


if __name__ == "__main__":
    sys.exit(main())
