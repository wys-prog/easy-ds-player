
from PIL import Image
import struct
import sys

def encode_png(input_path, output_path):
    image = Image.open(input_path).convert("RGBA")
    width, height = image.size

    with open(output_path, "wb") as f:
        # Header: magic, height, width
        f.write(struct.pack("<HHH", 0x4F43, height, width))

        # Raw RGBA8888 pixels
        f.write(image.tobytes())

    print(f"Encoded {input_path} -> {output_path}")

if __name__ == "__main__":
    encode_png(sys.argv[1], sys.argv[2])
