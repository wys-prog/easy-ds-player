#pragma once

#include <cstdio>

#ifdef __NDS__

namespace Data {
  static inline void generateFilename(char (&name)[5], uint32_t id) {
    constexpr char chars[] = "0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz_-";

    for (char i = 3; i >= 0; --i) {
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
      if (! data) {
        data = new T();
        FILE* f = fopen(code, "wb+");
        fread(data, sizeof(data), 1, f);
        fclose(f);
      }
      
      return data;
    }
    
    void unload (void) const {
      if (data) {
        FILE* f = fopen(code, "wb");
        fwrite(data, sizeof(data), 1, f);
        fclose(f);
      }

      delete data;
      data = nullptr;
    }
    
    void write (const T* data) {
      FILE* f = fopen(code, "wb");
      fwrite(data, sizeof(data), 1, f);
      fclose(f);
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