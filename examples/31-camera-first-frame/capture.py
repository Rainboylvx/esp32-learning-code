import argparse
import base64
import sys
import time
from pathlib import Path

import serial


def receive_photo(port: str) -> bytes:
    with serial.Serial(port, 115200, timeout=2, write_timeout=2) as connection:
        connection.reset_input_buffer()
        connection.write(b"p")
        deadline = time.monotonic() + 12
        while time.monotonic() < deadline:
            line = connection.readline()
            if not line.startswith(b"JPEG_BASE64 "):
                if line:
                    print(line.decode(errors="replace").rstrip(), file=sys.stderr)
                continue

            _, length, encoded = line.split(maxsplit=2)
            photo = base64.b64decode(encoded.strip(), validate=True)
            if len(photo) != int(length):
                raise ValueError("incomplete JPEG transfer")
            if not photo.startswith(b"\xff\xd8") or not photo.endswith(b"\xff\xd9"):
                raise ValueError("invalid JPEG markers")
            return photo

    raise TimeoutError("camera did not return a JPEG")


def main() -> None:
    parser = argparse.ArgumentParser(description="Save a JPEG from the P2 camera over USB serial.")
    parser.add_argument("port", help="ESP32-S3 native USB serial port, e.g. /dev/ttyACM0")
    parser.add_argument("output", type=Path, nargs="?", default=Path("first-frame.jpg"))
    args = parser.parse_args()

    try:
        photo = receive_photo(args.port)
        args.output.write_bytes(photo)
    except (OSError, ValueError) as exc:
        parser.exit(1, f"Capture failed: {exc}\n")

    print(f"Saved {args.output} ({len(photo)} bytes)")


if __name__ == "__main__":
    main()
