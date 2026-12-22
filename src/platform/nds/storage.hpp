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

#ifdef __NDS__

namespace Data {
  static inline void generateFilename(char (&name)[5], uint32_t id) {
    constexpr char chars[] = "0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz_-";

    for (unsigned i = 0; i < 3; --i) {
      name[i] = chars[id % 36];
      id /= 36;
    }

    name[4] = '\0';
  }

  template <typename T>
  class Storage {
  private:
    mutable T* data;
    char code[5]; /** Even if this could hold something like 9999 max files, EasyRPG-Player doesn't have this much 
                    * global variables! */

    inline static unsigned globcounter = 0;

  public:
    Storage (void): data(nullptr) {
      generateFilename(code, globcounter++);
    }

    Storage (const T& v): data(nullptr) {
      generateFilename(code, globcounter++);
      write(&v);
    }

    T* load (void) const {
      iprintf("l");
      if (! data) {
        iprintf(":");
        data = new T();
        FILE* f = fopen(code, "wb+");
        if (f) {
          iprintf("G");
          fread(data, sizeof(data), 1, f);
          fclose(f);
        }
      }
      
      return data;
    }
    
    void unload (void) const {
      iprintf("u");
      if (data) {
        FILE* f = fopen(code, "wb");
        if (f) {
          fwrite(data, sizeof(data), 1, f);
          fclose(f);
        }
      }

      delete data;
      data = nullptr;
    }
    
    void write (const T* data) {
      FILE* f = fopen(code, "wb");
      if (f) {
        fwrite(data, sizeof(data), 1, f);
        fclose(f);
      }
    }
  };

  template <typename T>
  class Read {
  private:
    const Storage<T>& storage;

  public:
    Read (const Storage<T>& _storage): storage(_storage) { storage.load(); }
    
    operator T&() {
      return *storage.data;
    }

    operator T() {
      return *storage.data;
    }

    T& operator*() {
      return *storage.load();
    }

    T* operator->() {
      return storage.load();
    }

    ~Read() {
      storage.unload();
    }
  };

  template <typename T>
  Read<T> read (const Storage<T>& storage) {
    return std::move(Read<T>(storage));
  }
}
#else
#warning TODO!!
#endif