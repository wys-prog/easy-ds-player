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

#include <type_traits>

#include "platform/nds/cached.hpp"

namespace NinDS::compatibility {
#ifdef __NDS__
  template <typename T>
  using Storage = NinDS::Stored<T>;
#else
  template <typename T>
  class Storage {
  private:
    mutable T real;

  public:
    using type = T;

    Storage (void) {}
    Storage (const char*) {}
    Storage (const T& v): real(v) {}
    Storage (const T& v, const char*): real(v) {}

    constexpr const T* load (void) const { return &real; }
    constexpr T* load (void) { return &real; }

    constexpr T readOrDefault (void) const { return real; }

    void store (void) const {}
    void reset (void) const {}

    void write (const T& value) const { real = value; }

    constexpr const char* filename (void) const { return nullptr; }
    void filename (const char*) {}
    void rm (void) const {}

    T read (void) { return real; }
    T readConst (void) const { return real; }
  };
#endif
}

namespace common = NinDS::compatibility;