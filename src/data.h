/*
 * data.h
 * Declarations for the data files helper functions.
 *
 * Copyright 2005-2006 by Dale McCoy.
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program; if not, write to the Free Software Foundation, Inc.
 * 51 Franklin Street, Fifth Floor, Boston, MA 02110-1301 USA.
 */

#ifndef _RENUM_DATA_H_INCLUDED_
#define _RENUM_DATA_H_INCLUDED_

#include <cstdio>
#include <cstdint>

#ifndef DATA
#define DATA() enum files{
#endif
#ifndef DATA_FILE
#define DATA_FILE(name) dat##name,
#endif
#ifndef END_DATA
#define END_DATA() FILES_MAX };
#endif

#include "data_table.h"

#define myfopen(file) _myfopen(dat##file, false)
FILE*_myfopen(files, bool);
int _CheckEOF(int,files,const char*,int);
int _GetCheckWord(FILE*,files,const char*,int);
void _myfread(FILE *, uint8_t *, size_t, files, const char *, int);

#define CheckEOF(ch,name) _CheckEOF(ch,dat##name,__FILE__,__LINE__)
#define GetCheckByte(name) CheckEOF(fgetc(pFile),name)
#define GetCheckWord(name) _GetCheckWord(pFile,dat##name,__FILE__,__LINE__)
#define myfread(pch,count,name) _myfread(pFile,pch,count,dat##name,__FILE__,__LINE__)

#endif//_RENUM_DATA_H_INCLUDED_
