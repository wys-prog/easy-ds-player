#pragma once

#include <cstdio>

namespace NinDS {
  template <typename T>
  struct TempStorage;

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

    constexpr auto filename (void) { return this->mypnam; }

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

    TempStorage<T> temp() const {
      return TempStorage(*this);
    }
  };

  template <typename T>
  struct TempStorage {
    T* data = nullptr;

    TempStorage (const Stored<T>& stored) {
      data = stored.load();
    }

    ~TempStorage (void) {
      stored.store();
    }
  };
}