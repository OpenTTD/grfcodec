#ifndef _TYPESIZE_H
#define _TYPESIZE_H

/*****************************************\
*                                         *
* TYPESIZE.H - Defines variable types     *
*         with a known memory size        *
*         Also defines macros for dealing *
*         with C/C++ exports              *
*                                         *
* Copyright (C) 2000 by Josef Drexler     *
*               <jdrexler@julian.uwo.ca>  *
*                                         *
* Permission granted to copy and redist-  *
* ribute under the terms of the GNU GPL.  *
* For more info please read the file      *
* COPYING which should have come with     *
* this file.                              *
*                                         *
\*****************************************/

#include <cstdint>
#include <bit>

#define HAVE_BYTES
#define HAVE_SHORTS
#define HAVE_LONGS
#define HAVE_LONGLONGS

#ifndef _MSC_VER
#define strnicmp strncasecmp
#define stricmp strcasecmp
#endif

#ifdef __BORLANDC__

// disable warnings for "condition is always false" and "unreachable code"
#pragma warn -ccc
#pragma warn -rch

#endif

#ifdef _MSC_VER
// disable warnings: conversion from $LARGE_SIZE to $SMALL_SIZE
#pragma warning(disable:4267 4244)
// ... conditional expression is constant
#pragma warning(disable:4127)
#endif

#undef maketype

#ifdef DOCHECK
void checksizes()
{
  if (
#ifdef HAVE_BYTES
	(sizeof( int8_t) != 1) ||
	(sizeof( uint8_t) != 1) ||
#endif
#ifdef HAVE_SHORTS
	(sizeof(int16_t) != 2) ||
	(sizeof(uint16_t) != 2) ||
#endif
#ifdef HAVE_LONGS
	(sizeof(int32_t) != 4) ||
	(sizeof(uint32_t) != 4) ||
#endif
#ifdef HAVE_LONGLONGS
	(sizeof(int64_t) != 8) ||
	(sizeof(uint64_t) != 8) ||
#endif
	(0)	// the ||(0) is so that all previous lines can end in ||
     )
	{
		printf("Fatal: Incorrectly sized variables.\n");
#define PRINT_SZ(t,s) printf("%s size = %d, expected = %d\n", #t, (int)sizeof(t), s)
#ifdef HAVE_BYTES
			PRINT_SZ(int8_t,1);
			PRINT_SZ(uint8_t,1);
#endif
#ifdef HAVE_SHORTS
			PRINT_SZ(int16_t,2);
			PRINT_SZ(uint16_t,2);
#endif
#ifdef HAVE_LONGS
			PRINT_SZ(int32_t,4);
			PRINT_SZ(uint32_t,4);
#endif
#ifdef HAVE_LONGLONGS
			PRINT_SZ(int64_t,8);
			PRINT_SZ(uint64_t,8);
#endif
#undef PRINT_SZ
		exit(254);
	}

}
#endif /* DOCHECK */

union multitype {
	uint32_t u32;
	int32_t s32;
	uint16_t u16[2];
	int16_t s16[2];
	uint8_t u8[4];
	int8_t s8[4];
};

static constexpr uint16_t BE_SWAP16(uint16_t value)
{
	if constexpr (std::endian::native == std::endian::big) {
		return (value >> 8) | (value << 8);
	}
	return value;
}

static constexpr uint32_t BE_SWAP32(uint32_t value)
{
	if constexpr (std::endian::native == std::endian::big) {
		return ((value >> 24) & 0xFF) | ((value >> 8) & 0xFF00) | ((value << 8) & 0xFF0000) | ((value << 24) & 0xFF000000);
	}
	return value;
}

#endif /* _TYPESIZE_H */

typedef unsigned int uint;
