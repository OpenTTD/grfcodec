/*****************************************\
*                                         *
* PCX.CC - A class to combine several     *
*         small images in one pcx file    *
*         as well as read them out        *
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

#include <algorithm>
#include <stdlib.h>
//#include <mem.h>

#include "pcxfile.h"


/***********************\
*						*
* class pcxfile			*
*						*
\***********************/

pcxfile::pcxfile()
{
	if (sizeof(pcxheader) != 128) {
		printf("Somebody's packing the PCX header, it's not 128 bytes large!");
		exit(254);
	}

	sx = -1;
	sy = -1;
	totaly = 0;
	subx = 0;
	px = 0;
	py = 0;
	bandy = -1;
	run = 0;
	curfile = nullptr;
	mfile = nullptr;
	header.window[2] = 65535;
	codecing = 0;
	paletted = true;

}

void pcxfile::setfile(std::unique_ptr<multifile> &&mfile)
{
	pcxfile::mfile = std::move(mfile);
	curfile = pcxfile::mfile->curfile();
}

void pcxfile::newfile(bool paletted, int sx)
{
	if (curfile) {    	// do we already have a file
		filedone(false);
	}

	// is it really a new file, or still the old one?
	if (getnextfile() || (header.window[2] == 65535)) {
		curfile = getcurfile();
		newheader(sx);
		totaly = 0;
		subx = 0;
		px = 0;
		py = 0;
	}

	this->paletted = paletted;
	filestart(paletted);
}

void pcxfile::newheader(int sx)
{
	static constexpr pcxheader baseheader = {
		.manuf = 10,
		.version = 5,
		.encoding = 1,
		.bpp = 8,
		.window = {0, 0, 65535, 65535},
		.dpi = {72, 72},
		.cmap = {},
		.reserved = 0,
		.nplanes = 1,
		.bpl = -1,
		.palinfo = 1,
		.screen = {-1, -1},
		.filler = {}
	};

	header = baseheader;
	header.window[2] = sx - 1;
	header.screen[0] = sx - 1;
	header.bpl = sx;
}

void pcxfile::startimage(bool paletted, int sx, int sy, int bandx, int bandy)
{
	pcxfile::sx = sx;
	pcxfile::sy = sy;
	pcxfile::bandx = bandx;
	pcxfile::bandy = bandy;

	newfile(paletted, sx);

	alloclines(bandy);

	thisbandy = bandy;
}

void pcxfile::alloclines(size_t newlines)
{
	while (bands.size() < newlines) {
		initline(bands.emplace_back(sx));
	}
}

void pcxfile::expirelines(size_t oldlines)
{
	size_t ey = totaly + bands.size();

	/* oldlines may be larger than the number of bands. Expire one line at
	 * a time, as we need to read each line too. */
	for (size_t i = 0; i != oldlines; ++i) {
		/* Move the first element to the end so we can reuse the line's allocation. */
		std::rotate(bands.begin(), bands.begin() + 1, bands.end());

		// Attempt to prevent reading past the end of file
		if (static_cast<int>(i + ey) < sy) initline(bands.back());
	}
}

void pcxfile::initline(std::span<CommonPixel> band)
{
	setline(band);
};


void pcxfile::endimage()
{
	if (px)
		newband();

	if (run)
		endencoding();

	bands.clear();

	filedone(true);
}

void pcxfile::newline()
{
	cx = 0;
	cy++;
}

void pcxfile::streamputpixel(CommonPixel colour)
{
	int x = subofsx(cx, 1);
	int y = subofsy(cy, 1);

	bands[y][x] = colour; // Colour mapping moved to pcxwrite::spritedone
	cx++;
}

void pcxfile::streamputpixel(CommonPixel *buffer, unsigned long datasize)
{
	for (unsigned long i=0; i<datasize; i++) {
		streamputpixel(buffer[i]);
		if ( (i % (px-1)) == (unsigned long) px-2)
			newline();
	}
}

CommonPixel pcxfile::streamgetpixel()
{
	int x = subofsx(cx, 0);
	int y = subofsy(cy, 0);

	cx++;
	if (x < 0 || y < 0)
		return CommonPixel(0, 0, 0, 0, 255);
	else
		return bands[y][x];
}

extern bool _mapAll;

void pcxfile::streamgetpixel(CommonPixel *buffer, unsigned long datasize)
{
	unsigned long i=0;
	CommonPixel colour;
	bool maybeGlyph=!_mapAll;
	for (; i<datasize; i++) {
		colour = streamgetpixel();
		maybeGlyph &= (colour.m < 3);
		buffer[i] = colour;
		if ( (i % px) == (unsigned long) px-1)
			newline();
	}
	if (!maybeGlyph)
		for(i=0; i<datasize; i++)
			buffer[i].m = (*getcolourmap)[buffer[i].m];
}

void pcxfile::putpixel(int x, int y, CommonPixel colour)
{
	colour.m = (*putcolourmap)[colour.m];
	bands[subofsy(y, 1)][subofsx(x, 1)] = colour;
}

void pcxfile::newband()
{
	if ( (totaly + thisbandy > sy) && (thisbandy <= sy) ) {	// would be too large
		newfile(this->paletted, sx);
	}

	totaly += thisbandy;

	for (int y = 0; y < thisbandy; y++) {
		startencoding();
		encodebytes(bands[y]);
		endencoding();
	}

	for (std::span<CommonPixel> band : bands) {
		initline(band);
	}

	subx=0;
	px=0;

	thisbandy = bandy;

	// while testing only...
//  filedone(false);
}

void pcxfile::startencoding()
{
	if (codecing == 1)
		return;

	run = 0;
	codecing = 1;
}

void pcxfile::startdecoding()
{
	if (codecing == 2)
		return;

	run = 0;
	codecing = 2;
}

void pcxfile::encodebytes(std::span<const CommonPixel> band)
{
	if (codecing != 1) {
		printf("%s: I'm not encoding, but got a byte?\n", this->filename());
		exit(2);
	}

	for (auto it = band.begin(); it != band.end(); /* nothing */) {
		uint8_t byte = it->m;
		++it;

		int thisrun = 1;
		while (it != band.end() && (byte == it->m) && (thisrun < 0x3f)) {
			thisrun++;
			++it;
		}

		if (thisrun > 1 || (byte & 0xc0) == 0xc0)
			fputc(thisrun | 0xc0, curfile);
		fputc(byte, curfile);
	}
}

void pcxfile::encodebytes(const CommonPixel &pixel, int num)
{
	uint8_t byte = pixel.m;
	int thisrun;

	if (codecing != 1) {
		printf("%s: I'm not encoding, but got a byte?\n", this->filename());
		exit(2);
	}

	while (num) {
		thisrun = num;
		if (thisrun > 0x3f)
			thisrun = 0x3f;

		if ((thisrun > 1) || ( (byte & 0xc0) == 0xc0) )
			fputc(thisrun | 0xc0, curfile);
		fputc(byte, curfile);
		num -= thisrun;
	}
}

void pcxfile::decodebytes(std::span<CommonPixel> band)
{
	uint8_t byte = 0;

	if (codecing != 2) {
		printf("%s: I'm not decoding, but am supposed to return a byte?\n", this->filename());
		exit(2);
	}

	auto it = band.begin();

	if (run > 0) {
		int used = std::min<int>(run, std::distance(it, band.end()));
		for (int i = 0; i < used; ++i, ++it) it->m = byte;
		run -= used;
	}

	while (it != band.end()) {
		byte = fgetc(curfile);
		if ((byte & 0xc0) == 0xc0) { // it's a run of equal bytes
			run = byte & 0x3f;
			byte = fgetc(curfile);

			int used = std::min<int>(run, std::distance(it, band.end()));
			for (int i = 0; i < used; ++i, ++it) it->m = byte;
			run -= used;
		} else {
			it->m = byte;
			++it;
		}
	}

	return;
}

void pcxfile::endencoding()
{
	codecing = 0;
}

int pcxfile::subofsx(int x, int checkbound)
{
	int ofsx = subx + x + dx;
	if (ofsx >= sx) {
		if (checkbound) {
			printf("\n%s: ofsx too large: is %d=%d+%d+%d, sx=%d\n", this->filename(), ofsx, subx, x, dx, sx);
			exit(2);
		} else {
			return -1;
		}
	}
	return ofsx;
}

int pcxfile::subofsy(int y, int checkbound)
{
	int ofsy = y + dy;
	if (static_cast<size_t>(ofsy) >= bands.size()) {
		if (checkbound) {
			printf("\n%s: ofsy too large\n", this->filename());
			exit(2);
		} else {
			return -1;
		}
	}
	return ofsy;
}

void pcxfile::installreadmap(const ColourMap &map)
{
	getcolourmap = &map;
}

void pcxfile::installwritemap(const ColourMap &map)
{
	putcolourmap = &map;
}

void pcxfile::be_swapheader(pcxheader& header)
{
	header.window[0] = BE_SWAP16(header.window[0]);
	header.window[1] = BE_SWAP16(header.window[1]);
	header.window[2] = BE_SWAP16(header.window[2]);
	header.window[3] = BE_SWAP16(header.window[3]);
	header.dpi[0] = BE_SWAP16(header.dpi[0]);
	header.dpi[1] = BE_SWAP16(header.dpi[1]);
	header.bpl = BE_SWAP16(header.bpl);
	header.palinfo = BE_SWAP16(header.palinfo);
	header.screen[0] = BE_SWAP16(header.screen[0]);
	header.screen[1] = BE_SWAP16(header.screen[1]);
}
