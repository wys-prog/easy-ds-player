#pragma once

#include <stdint.h>
#include "color.h"
#include <nds.h>
#include <nds/arm9/video.h>

namespace NinDS::GraphicSoftware {
  using col16 = uint16_t;

  /**
   * @brief We use 8 bits in order to store screen coordinates for both memory
   * but also for safety. When an incrementation exceeds 8 bits max size, it flows down to 0.
   * This can be cool to also make a kind of "mirror"!
   */
  using ndpos = uint8_t;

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
   * @param height Last Y coordinate (INCLUDED!!)
   * @param width Last X coordinate (INCLUDED!!)
   */
  void drawImage (ndpos y, ndpos x, ndpos height, ndpos width, col16* buff) ITCM_CODE;

  /**
   * @brief Draws an image from x;y until x+height;y+width, using pixels from buff, which should be a rectangle.
   * @param x X coordinate
   * @param y Y coordinate
   * @param height Last Y coordinate (INCLUDED!!)
   * @param width Last X coordinate (INCLUDED!!)
   */
  void drawImage (ndpos y, ndpos x, ndpos height, ndpos width, Color* buff) ITCM_CODE;

  /**
   * @brief Clears the screen with a given 16-bits color.
   */
  void clear (col16) ITCM_CODE;

  /**
   * @brief Clears the screen with a given managed color.
   */
  void clear (Color) ITCM_CODE;

  constexpr inline uint16_t toRGB15(const Color& p) {
    return RGB15(p.red >> 3, p.green >> 3, p.blue >> 3);
  }
}