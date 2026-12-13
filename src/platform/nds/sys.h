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

#ifndef _NDS_SYS_H_
#define _NDS_SYS_H_

#include <nds.h>

#ifdef __cplusplus
extern "C" {
#endif // __cplusplus

MK_NORETURN void crash (const char*) ITCM_CODE;

#ifdef __cplusplus
}
#endif // __cplusplus

#endif // _NDS_SYS_H_