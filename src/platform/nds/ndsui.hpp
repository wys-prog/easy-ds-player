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

#include <stdint.h>
#include "color.h"
#include <nds.h>
#include <nds/arm9/video.h>

#include "bitmap.h"

namespace NinDS::GraphicSoftware {
  using col16 = uint16_t;
  using ndpos = uint16_t;

  void init (void);

  /** 
   * @brief Draws a single pixel at `x` and `y` with the 16-bits color `color`.
   * @param x X coordinate
   * @param y Y coordinate
   * @param color Color.
   */
  void drawPixel (ndpos y, ndpos x, col16 color) ITCM_CODE;

  /**
   * @brief Draws an image from x;y until x+height;y+width, using pixels from buff, which should be a rectangle.
   * @param x X coordinate
   * @param y Y coordinate
   * @param height Last Y coordinate
   * @param width Last X coordinate
   */
  void drawImage (ndpos y, ndpos x, ndpos height, ndpos width, col16* buff) ITCM_CODE;

  /**
   * @brief Draws an image from x;y until x+height;y+width, using pixels from buff, which should be a rectangle.
   * @param x X coordinate
   * @param y Y coordinate
   * @param height Last Y coordinate
   * @param width Last X coordinate
   */
  void drawImage (ndpos y, ndpos x, ndpos height, ndpos width, Color* buff) ITCM_CODE;
  
  
  /**
   * @brief Draws an image from x;y until x+height;y+width, using pixels from buff, which should be a rectangle.
   * @param x X coordinate
   * @param y Y coordinate
   * @param height Last Y coordinate
   * @param width Last X coordinate
   * @param pitch Pitch
   */
  void drawImage (ndpos y, ndpos x, ndpos height, ndpos width, Color* buff, int pitch) ITCM_CODE;

  /**
   * @brief Clears the screen with a given 16-bits color.
   */
  void clear (col16) ITCM_CODE;

  /**
   * @brief Clears the screen with a given managed color.
   */
  void clear (Color) ITCM_CODE;

  void present(const Bitmap& screen, uint16_t* vram) ITCM_CODE;

  constexpr inline uint16_t toRGB15(Color color) {
    return RGB15(color.red >> 3, color.green >> 3, color.blue >> 3) | BIT(15);
  }
}