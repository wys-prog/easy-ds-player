
from PIL import Image
import struct
import sys


def encode_png(input_path, output_path):
    image = Image.open(input_path).convert("RGBA")
    width, height = image.size

    if width > 65535 or height > 65535:
        raise ValueError("Image dimensions must be <= 65535")

    with open(output_path, "wb") as f:
        # Header: magic, height, width
        f.write(struct.pack("<HHH", 0x4F43, height, width))

        # RGBA8888: 8 bits per channel, 32 bits per pixel
        for r, g, b, a in image.getdata():
            f.write(struct.pack("<BBBB", r, g, b, a))

    print(f"Encoded {input_path} -> {output_path}")
    print(f"Resolution: {width}x{height}")
    print("Format: RGBA8888 (32-bit)")


if __name__ == "__main__":
    if len(sys.argv) != 3:
        print("Usage: python encode.py input.png output.bin")
        sys.exit(1)

    encode_png(sys.argv[1], sys.argv[2])
