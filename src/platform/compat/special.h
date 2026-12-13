#ifndef __EP_SPECIAL_H__
#define __EP_SPECIAL_H__

#ifdef __NDS__
#include <nds.h>

#define WELL_PLACED_FUNC ITCM_CODE
#define WELL_PLACED_GLOB DTCM_DATA
#define WELL_PLACED_BSS  DTCM_BSS
#else
#define WELL_PLACED_FUNC
#define WELL_PLACED_GLOB
#define WELL_PLACED_BSS
#endif // __NDS__

#endif // __EP_SPECIAL_H__