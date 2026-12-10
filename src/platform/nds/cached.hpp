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

#include <cstdio>

namespace NinDS {
  template <typename T>
  class Stored {
  private:
    const char* mypnam;
    mutable T* value = nullptr;

  public:
    using type = T;

    Stored (const char* pnam): mypnam(pnam) {
      /** Here, i will not nor fill the file with zeros, nor
       * allocate it as both would use more memory and make the
       * binary increase. Of course, it might be a little, but
       * bit by bit ends in a meal!
       */
    }

    Stored (void): mypnam(nullptr) {}

    Stored (const T& v): mypnam(nullptr) {
      value = new T();
      
      if (value) *value = v;
    }
    
    Stored (const T& v, const char* nam): mypnam(nam) {
      this->write(v);
    }

    ~Stored (void) {
      if (value) {
        FILE* fbuff = fopen(mypname, "wb");
        fwrite(value, sizeof(value), 1, fbuff);
        fclose(fbuff);
      }
    }

    T* load (void) const {
      if (value) {
        return value;
      } else {
        FILE* fbuff = fopen(mypname, "rb");
        value = new T();
        if (! value) return nullptr;
        fread(value, sizeof(value), 1, fbuff);
        fclose(fbuff);
        return value;
      }
    }

    T readOrDefault (void) const {
      if (load()) return *value;
      return T{};
    }
    
    void store (void) const {
      FILE* fbuff = fopen(mypname, "rb");  
      fwrite(&value, sizeof(value), 1, fbuff);
      fclose(fbuff);
      free(value);
      delete value;
      value = nullptr;

      return value;
    }

    void reset (void) const {
      value = nullptr;
    }

    void write (const T& value) const {
      FILE* fbuff = fopen(mypname, "wb");
      fwrite(&value, sizeof(value), 1, fbuff);
      fclose(fbuff);
    }

    auto filename (void) const { return this->mypnam; }

    void filename (const char* nam) {
      this->mypname = nam;
    }

    void rm (void) const {
      if (value) {
        delete value;
        value = nullptr;
      }

      remove(mypnam);
    }

    /** @brief Prefer this for scoped access. You may use it in enclosed scopes too, in order to leave more space! */
    T read (void) {
      T temporal{};
      FILE* fbuff = fopen(mypname, "rb");
      fread(&temporal, sizeof(temporal), 1, fbuff);
      fclose(fbuff);
      return temporal;
    }

    T readConst (void) const {
      T temporal{};
      FILE* fbuff = fopen(mypname, "rb");
      fread(&temporal, sizeof(temporal), 1, fbuff);
      fclose(fbuff);
      return temporal;
    }
  };
}