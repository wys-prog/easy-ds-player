/**
 * wyswys
 * 
 * east-ds-player -- A free and open source project that targets supporting EasyRPG-Player on Nintendo DS.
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

#define NDS_STRINGDB_PATH "stdb.bin"

#include "stringdb.hpp"
#include <fstream>

namespace NinDS::StringDB {
  std::string load (unsigned id) {
    /**
     * We do trust a file. In deed, this is slower. But whenever we do print, it is when we do need it,
     * and printing itself is slow. Errors cases can be slow too, anyways we generally leave after an error.
     */

    
  }
}