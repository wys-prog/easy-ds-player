#include "ndsbm.hpp"

bool LoadNDSBitmap(const char *path, NDSBitmap &bmp) {
  FILE *f = fopen(path, "rb");
  if (!f)
    return false;

  char magic[4];

  if (fread(magic, 1, 4, f) != 4 || magic[0] != 'N' 
    || magic[1] != 'D' || magic[2] != 'S' || magic[3] != 'B') {
    fclose(f);
    return false;
  }

  if (fread(&bmp.width, 2, 1, f) != 1 || fread(&bmp.height, 2, 1, f) != 1) {
    fclose(f);
    return false;
  }

  if (bmp.width == 0 || bmp.height == 0) {
    fclose(f);
    return false;
  }

  size_t size = (size_t)bmp.width * bmp.height * 2;

  bmp.pixels = (u16 *)malloc(size);

  if (!bmp.pixels) {
    fclose(f);
    return false;
  }

  if (fread(bmp.pixels, 1, size, f) != size) {
    free(bmp.pixels);
    bmp.pixels = nullptr;
    fclose(f);
    return false;
  }

  fclose(f);
  return true;
}