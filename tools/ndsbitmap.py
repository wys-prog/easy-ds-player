
#!/usr/bin/env python3

import sys
import struct
from PIL import Image


def encode_ndsb(input_path, output_path):
    # Load image and convert to RGB
    img = Image.open(input_path).convert("RGB")

    width, height = img.size

    if width == 0 or height == 0:
        raise ValueError("Invalid image dimensions")

    if width > 65535 or height > 65535:
        raise ValueError("Image dimensions exceed u16 limits")

    pixels = img.load()

    with open(output_path, "wb") as f:
        # Magic signature
        f.write(b"NDSB")

        # Width and height (u16, little-endian)
        f.write(struct.pack("<HH", width, height))

        # Pixel data: RGB555
        for y in range(height):
            for x in range(width):
                r, g, b = pixels[x, y]

                # Convert RGB888 to RGB555
                r5 = r >> 3
                g5 = g >> 3
                b5 = b >> 3

                color = (r5 << 0) | (g5 << 5) | (b5 << 10)

                # Write u16 (little-endian)
                f.write(struct.pack("<H", color))

    print(f"Successfully converted {input_path} to {output_path}")
    print(f"Dimensions: {width}x{height}")
    print(f"File size: {8 + width * height * 2} bytes")


if __name__ == "__main__":
    if len(sys.argv) != 3:
        print("Usage: python ndsb_encoder.py input_image output.ndsb")
        sys.exit(1)

    encode_ndsb(sys.argv[1], sys.argv[2])
