/**
 * wyswys
 * 
 * easy-ds-player -- A free and open source project that targets supporting EasyRPG-Player on Nintendo DS.
 * 
 * You may not use this file without specifying that sources from wys-prog, and may refer him.
 * A minimal reference would be Github username (wys-prog), but using his Github page is much more
 * prefered (https://github.com/wys-prog).
 * 
 * This file does not provide you any WARRANTY nor a least a take of RESPONSABILITY, but shall you know what
 * usage you are doing of it ; And if not, you truly are culprit of your deeds!
 * 
 * This file is depending on EasyRPG-Player (https://github.com/EasyRPG/Player), and may not be used in a context
 * that does not accords with Player's usage policies.
 */

#pragma once

#include <cstdint>
#include <cstdio>
#include <vector>

#include "color.h"
#include "bitmap.h"

namespace NinDS::NCoco {
  /**
   * file format:
   * <magic><header><codes...><extra...?>
   * 
   * NCoco: Nintendo Color Cache file format. A lightweight way to
   * store images in a very raw format. This format is made for loading images
   * rapidly, rather optimizing file size.
   */

  /**
   * @brief Header of NColorCache file format.
   */
  struct Header {
    uint16_t magic;
    uint16_t height;
    uint16_t width;
  };

  struct Img {
    std::vector<Color> pixels;
    uint16_t height, width;
  };

  constexpr uint16_t MAGIC = 0x4F43;

  /** The engine expects colors already multiplied by their alpha. */
  inline void premultiply (Color* row, int count) {
    for (int i = 0; i < count; i++) {
      Color& c = row[i];
      c.red   = c.red   * c.alpha / 255;
      c.green = c.green * c.alpha / 255;
      c.blue  = c.blue  * c.alpha / 255;
    }
  }

  inline bool readHeader (FILE* file, Header& header) {
    return fread(&header, sizeof(header), 1, file) == 1
      && header.magic == MAGIC && header.width > 0 && header.height > 0;
  }

  /** Loads the raw (not premultiplied) pixels. Empty image on failure. */
  inline Img load (const char* path) {
    Img image {};
    FILE* file = fopen(path, "rb");
    if (!file) return image;

    Header header{};
    if (readHeader(file, header)) {
      image.pixels.resize(header.height * header.width);
      if (fread(image.pixels.data(), sizeof(Color), image.pixels.size(), file) == image.pixels.size()) {
        image.width = header.width;
        image.height = header.height;
      } else {
        image.pixels.clear();
      }
    }

    fclose(file);
    return image;
  }

  /**
   * Loads an image ready for blitting. Requires the R8G8B8A8 pixel format.
   * @param flags Bitmap::Flags, e.g. Flag_ReadOnly | Flag_Chipset for chipsets
   * @return nullptr on failure
   */
  inline BitmapRef loadRef (const char* path, uint32_t flags = Bitmap::Flag_ReadOnly) {
    iprintf("loading %s: ", path);
    FILE* file = fopen(path, "rb");
    if (!file) {
      return nullptr;
    }

    BitmapRef image;
    Header header{};
    if (readHeader(file, header)) {
      image = Bitmap::Create(header.width, header.height, true);
      auto* row = static_cast<uint8_t*>(image->pixels());

      for (int y = 0; y < header.height; y++, row += image->pitch()) {
        Color* pixels = reinterpret_cast<Color*>(row);
        if (fread(pixels, sizeof(Color), header.width, file) != header.width) {
          image.reset();
          break;
        }
        premultiply(pixels, header.width);
      }

      if (image) image->CheckPixels(flags);
      iprintf("ok\n");
    }
    
    fclose(file);
    return image;
  }
}