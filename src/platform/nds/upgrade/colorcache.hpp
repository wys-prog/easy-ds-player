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

#include <vector>
#include <cstdint>

#include "color.h"
#include "bitmap.hpp"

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

  inline Img load (const char* path) {
    iprintf("loading %s...", path);
    Img image {};
    FILE* file = fopen(path, "rb");

    if (file) {
      iprintf("ok!\n");
      Header header{};
      fread(&header, sizeof(header), 1, file);
      image.pixels.resize(header.height * header.width);

      for (uint32_t i = 0; i < header.height * header.width; i++) {
        uint32_t pixel;
        fread(&pixel, sizeof(pixel), 1, file);
        Color color;
        color.red   = (pixel      ) & 0x1F;
        color.green = (pixel >>  5) & 0x1F;
        color.blue  = (pixel >> 10) & 0x1F;
        color.alpha = (pixel >> 15) & 0x1F;
        image.pixels[i] = color;
      }

      fclose(file);
    }

    return image;
  }

  inline BitmapRef loadRef (const char* path) {
    FILE* file = fopen(path, "rb");

    if (file) {
      Header header{};
      fread(&header, sizeof(header), 1, file);
      BitmapRef image = Bitmap::Create(header.width, header.height, true);

      for (uint32_t i = 0; i < header.height * header.width; i++) {
        Color color;
        fread(&color, sizeof(color), 1, file);
        ((Color*)image->pixels())[i] = color;
      }
      return image;
    }

    fclose(file);
    return nullptr;
  }
}