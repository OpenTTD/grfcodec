/*
 * data_table.h
 * Definition of the 'data' file table.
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

/* No include guards as this is supposed to be included twice. Do not include yourself. */

DATA()
DATA_FILE(79Dv)
DATA_FILE(B)
DATA_FILE(5)
DATA_FILE(TextIDs)
DATA_FILE(callbacks)
DATA_FILE(langs)
DATA_FILE(versions)

DATA_FILE(feat)
DATA_FILE(0)
DATA_FILE(2v)
DATA_FILE(D)
DATA_FILE(IDs)
DATA_FILE(4)
DATA_FILE(2r)

/*
 * To add a new data files, pick a name (matching the regex [0-9a-zA-Z_]*),
 * add a DATA_FILE(name) macro here, and add a static const char _datname[]
 * to data.cpp. (Preferably in the same order as above. More instructions
 * immediately before the definition of _datfeat, and  after the last
 * _dat* definiton.)
 * Files that depend on feat.dat must appear after it; files that do not must
 * appear before it.
 *
 * Open the file with FILE*pFile=myfopen(name);. myfopen (re)writes, if
 * necessary, name.dat and returns a non-null input FILE*.
 * Read from the file using standard C file IO functions, or the four
 * #defines below. CheckEOF errors if ch==EOF and returns ch. GetCheck*
 * returns a byte/word read from pFile, and will error if insufficient data
 * is present. GetCheckWord (and ...Dword, if/when implemented) read
 * words/dwords little-endian. myfread uses fread to read count bytes into
 * pch, and errors if insufficient bytes are present.
 * name is used to generate proper error messages.
 *
 * Close the file with fclose(), as normal.
 * Unless you have a very good reason, do not call the FILE* anything other
 * than pFile. The GetCheck*s all assume that the FILE* is pFile.
 */

END_DATA()
