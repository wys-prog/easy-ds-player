
from PIL import Image
import struct
import sys

def encode_png(input_path, output_path):
    image = Image.open(input_path).convert("RGBA")
    width, height = image.size

    with open(output_path, "wb") as f:
        # Header: magic, height, width
        f.write(struct.pack("<HHH", 0x4F43, height, width))

        for r, g, b, a in image.getdata():
            # Convert RGBA8888 to RGB5551
            pixel = (
                ((r >> 3) & 0x1F) |
                (((g >> 3) & 0x1F) << 5) |
                (((b >> 3) & 0x1F) << 10) |
                ((1 if a >= 128 else 0) << 15)
            )

            f.write(struct.pack("<H", pixel))

    print(f"Encoded {input_path} -> {output_path}")

if __name__ == "__main__":
    encode_png(sys.argv[1], sys.argv[2])
