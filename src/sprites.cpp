/*****************************************\
*                                         *
* SPRITES.C - A couple of routines to     *
*             decode and encode TTD .GRF  *
*             sprites                     *
*                                         *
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

#include <span>
#include <stdlib.h>
#include <map>
#include <vector>

#include "sprites.h"
#include "grfcomm.h"

int maxx = 0, maxy = 0, maxs = 0;

static int decodetile(const uint8_t *buffer, uint sx, uint sy, std::vector<CommonPixel> &imgbuffer, size_t tilesize, bool has_mask, bool rgba, int grfcontversion)
{
	bool long_format = tilesize > 65535;
	bool long_chunk  = grfcontversion == 2 && sx > 256;
	buffer += SpriteInfo::Size(grfcontversion);

	if (grfcontversion == 2 && tilesize <= sy * (long_format ? 4 : 2)) return -1;

	for (uint y = 0; y < sy; ++y) {
		size_t offset;
		if (long_format) {
			offset = y * sizeof(uint32_t);
			offset = buffer[offset + 3] << 24 | buffer[offset + 2] << 16 | buffer[offset + 1] << 8 | buffer[offset + 0];
		} else {
			offset = y * sizeof(uint16_t);
			offset = buffer[offset + 1] << 8 | buffer[offset + 0];
		}

		bool islast;
		size_t chunkstart = 0;
		size_t len;
		size_t ofs;
		do {
			if (long_chunk) {
				if (grfcontversion == 2 && offset + 3 >= tilesize) return -1;
				islast = (buffer[offset + 1] & 0x80) != 0;
				len = (buffer[offset + 1] & 0x7f) << 8 | buffer[offset + 0];
				ofs = buffer[offset + 3] << 8 | buffer[offset + 2];
				offset += 4;
			} else {
				if (grfcontversion == 2 && offset + 1 >= tilesize) return -1;
				islast = (buffer[offset] & 0x80) != 0;
				len = buffer[offset++] & 0x7f;
				ofs = buffer[offset++];
			}

			// fill from beginning of last chunk to start
			// of this one, with "background" colour
			for (size_t x = chunkstart; x < ofs; ++x) {
				imgbuffer.emplace_back();
			}

			// then copy the number of actual bytes
			const uint8_t *obuffer = buffer + offset;
			if (grfcontversion == 2 && offset + len > tilesize) return -1;

			for (size_t x = 0; x < len; ++x) {
				CommonPixel &p = imgbuffer.emplace_back();
				obuffer = p.Decode(obuffer, has_mask, rgba);
			}
			offset += obuffer - (buffer + offset);
			chunkstart = ofs + len;

		} while (!islast);

		// and fill from the end of the last chunk to the
		// end of the line
		for (size_t x = chunkstart; x < sx; ++x) {
			imgbuffer.emplace_back();
		}
	}

	return 1;
}

static int decoderegular(const uint8_t *buffer, int sx, int sy, std::vector<CommonPixel> &imgbuffer, bool has_mask, bool rgba, int grfcontversion)
{
	buffer += SpriteInfo::Size(grfcontversion);
	for (int y=0; y<sy; y++) {
		for (int x=0; x<sx; x++) {
			CommonPixel &p = imgbuffer.emplace_back();
			buffer = p.Decode(buffer, has_mask, rgba);
		}
	}

	return 1;
}

static long uncompress(unsigned long size, uint8_t* in, unsigned long *insize, uint8_t* out, unsigned long outsize, int spriteno, int grfcontversion)
{
	unsigned long inused, datasize, compsize, *testsize;

	const int infobytes = SpriteInfo::Size(grfcontversion);
	memcpy(out, in, infobytes);

	testsize = &datasize;
	if (grfcontversion == 2 || SIZEISCOMPRESSED(in[0]))	// size is the compressed size
		testsize = &compsize;

	compsize = infobytes;		// initially we only have the info data
	datasize = infobytes;
	in += infobytes;
	inused = infobytes;

	while (*testsize < size) {
		int8_t code = * ( (int8_t*) in++);
		if (++inused > *insize)
			break;

		compsize++;

		if (code < 0) {
			uint8_t ofs = *(in++);
			inused++;

			compsize++;

			unsigned long count = -(code >> 3);
			unsigned long offset = ( (code & 7) << 8) | ofs;

			if (datasize < offset) {
				printf("\nOffset too large in sprite %d!\n", spriteno);
				exit(2);
			}

			if (datasize + count > outsize)
				return -2*(datasize + count);

			uint8_t* copy_src = out + datasize - offset;
			uint8_t* copy_dest = out + datasize;
			for(unsigned long i = 0; i < count; i++) {
				*copy_dest = *copy_src; copy_dest++; copy_src++;
			}

			datasize += count;
		} else {
			unsigned long skip = code;
			if (code == 0)
				skip = 128;

			if (datasize + skip > outsize)
				return -2*(datasize + skip);

			memmove(out+datasize, in, skip);
			in += skip;
			inused += skip;

			compsize += skip;
			datasize += skip;
		}
	}

	if (inused > *insize) {
		printf("\nNot enough input data for decompression of sprite %d\n", spriteno);
		exit(2);
	}

	*insize = inused;
	return datasize;
}

void SpriteInfo::writetobuffer(uint8_t *buffer, int grfcontversion)
{
	int i = 0;
	if (grfcontversion == 2) {
		/* Copy bits 3, 4, 6 of the nfo and make it, for now, an 8bpp normal GRF. */
		uint8_t img=0;
		switch(this->depth){
			case DEPTH_8BPP:  img=0x04; break;
			case DEPTH_32BPP: img=0x03; break;
			case DEPTH_MASK:  img=0x07; break;
		}
		buffer[i++] = img | (this->info & (1 << 3 | 1 << 4 | 1 << 6));
		buffer[i++] = this->zoom;
		buffer[i++] = this->ydim & 0xFF;
		buffer[i++] = this->ydim >> 8;
	} else {
		buffer[i++] = this->info;
		buffer[i++] = this->ydim;
	}
	buffer[i++] = this->xdim & 0xFF;
	buffer[i++] = this->xdim >> 8;
	buffer[i++] = this->xrel & 0xFF;
	buffer[i++] = this->xrel >> 8;
	buffer[i++] = this->yrel & 0xFF;
	buffer[i++] = this->yrel >> 8;
}

void SpriteInfo::readfromfile(const char *action, int grfcontversion, FILE *grf, int spriteno)
{
	if (grfcontversion == 2) {
		uint8_t data = fgetc(grf);
		/* According to the documentation bit 0 must always be set, and bits 3, 4, 6 are the same as in the nfo. */
		this->info = (1 << 0) | (data & (1 << 3 | 1 << 4 | 1 << 6));
		switch(data&0x7){
			case 0x03: this->depth=DEPTH_32BPP; break;
			case 0x04: this->depth=DEPTH_8BPP; break;
			case 0x07: this->depth=DEPTH_MASK; break;
			default: {
				printf("\nUnknown colour depth %02x for sprite %d. GRFCodec currently only supports M, RGBA and RGBAM formats.\n", data&0x7, spriteno);
				exit(2);
			}
		}
		this->zoom = fgetc(grf);
		this->ydim = readword(action, grf);
	} else {
		this->info = fgetc(grf);
		this->depth = DEPTH_8BPP;
		this->zoom = 0;
		this->ydim = fgetc(grf);
	}
	this->xdim = readword(action, grf);
	this->xrel = readword(action, grf);
	this->yrel = readword(action, grf);
}

static void writesprite(bool first, spritestorage *image_writer, spriteinfowriter *info_writer, std::span<CommonPixel> image, SpriteInfo info, int spriteno)
{
	image_writer->setsize(info.xdim, info.ydim);
	info_writer->addsprite(first, image_writer->filename(), image_writer->curspritex(), image_writer->curspritey(), info);

	/* Ensure the image size is correct for the dimensions. */
	if (image.size() != static_cast<size_t>(info.xdim) * info.ydim) {
		printf("\nError: unexpected image size %zu, expected %zu, for sprite %d\n", image.size(), static_cast<size_t>(info.xdim) * info.ydim, spriteno);
		exit(2);
	}

	auto it = image.begin();
	for (uint y = 0; y < info.ydim; ++y) {
		for (uint x = 0; x < info.xdim; ++x) {
			image_writer->nextpixel(*it++);
		}
		image_writer->newrow();
	}
	image_writer->spritedone(info.xdim, info.ydim);
}

extern std::map<uint, off_t> _sprite_offsets;

int decodesprite(FILE *grf, spritestorage *imgpal, spritestorage *imgrgba, spriteinfowriter *writer, int spriteno, int grfcontversion)
{
	static const char *action = "decoding sprite";
	unsigned long size, datasize, inbufsize, outbufsize, startpos, returnpos = 0;
	SpriteInfo info;
	uint8_t *inbuffer, *outbuffer;
	int sx, sy;

	if (!writer || !imgpal) {
		printf("\nparameter is nullptr!\n");
		exit(2);
	}

	size = readspritesize(action, grfcontversion, grf);
	if (size == 0) return 0;

	startpos = ftell(grf);
	uint8_t inf;
	cfread(action, &inf, 1, 1, grf);
	uint32_t id = 0;

	if (grfcontversion == 2 && inf == 0xfd) {
		// Jump to the data offset
		id = readdword(action, grf);
		returnpos = ftell(grf);

		uint32_t dataoffset = _sprite_offsets[id];
		fseek(grf, dataoffset, SEEK_SET);
	}

	long result;
	for (int i = 0;; i++) {
		if (returnpos != 0) {
			uint32_t dataid = readdword(action, grf);
			if (id != dataid) {
				if (i > 0) break;
				printf("\nUnexpected id for sprite %d; expected %d got %d\n", spriteno, (int)id, (int)dataid);
				exit(2);
			}
			size = readdword(action, grf);
			if (size == 0) {
				printf("\nUnexpected size for sprite %d; expected non-zero got %d\n", spriteno, (int)size);
				exit(2);
			}

			startpos = ftell(grf);
			cfread(action, &inf, 1, 1, grf);
		}

		if (inf == 0xff) {
			if (returnpos != 0) size--;

			imgpal->setsize(1, 0);
			outbuffer = (uint8_t*) malloc(size);
			//outbuffer[0] = 0xff;
			cfread(action, outbuffer, 1, size, grf);
			writer->adddata(size, outbuffer/*+1*/);
			imgpal->spritedone();
			result = 1;

			if (returnpos == 0) return result;
			break;
		}

		fseek(grf, startpos, SEEK_SET);
		info.readfromfile(action, grfcontversion, grf, spriteno);

		if(info.zoom >= ZOOM_LEVELS){
			printf("\nUnknown zoom level %02x for sprite %d\n", info.zoom, spriteno);
			exit(2);
		}

		sx = info.xdim;
		sy = info.ydim;
		const int infobytes = SpriteInfo::Size(grfcontversion);
		outbufsize = 0L + sx * sy + infobytes;

		if (grfcontversion == 2 && HASTRANSPARENCY(info.info)) size -= 4;

		if (grfcontversion == 2 || SIZEISCOMPRESSED(info.info)) {	// compressed size stated
			inbufsize = size;
			// assume uncompressed is max. twice the compressed
			outbufsize <<= 1;
		} else {
			// assume compressed is max 12% larger than uncompressed (overhead etc.)
			inbufsize = size + (size >> 3);
		}

		if (HASTRANSPARENCY(info.info)) {
			outbufsize += 0L + info.ydim * 4;
		}

		inbuffer = (uint8_t*) malloc(inbufsize);
		outbuffer = (uint8_t*) malloc(outbufsize);
		if (!inbuffer || !outbuffer) {
			printf("\nError allocating sprite buffer, want %lu for sprite %d\n", inbufsize + outbufsize, spriteno);
			exit(2);
		}

		unsigned long tilesize = 0;
		do {
			fseek(grf, startpos, SEEK_SET);
			if (grfcontversion == 2 && HASTRANSPARENCY(info.info)) {
				int tmp = fread(inbuffer, 1, infobytes, grf);
				tilesize = readdword(action, grf);
				inbufsize = tmp + fread(inbuffer + infobytes, 1, inbufsize - infobytes, grf);
			} else {
				inbufsize = fread(inbuffer, 1, inbufsize, grf);
			}
			if (inbufsize == 0) {
				printf("\nError reading sprite %d\n", spriteno);
				exit(2);
			}
			result = uncompress(size, inbuffer, &inbufsize, outbuffer, outbufsize, spriteno, grfcontversion);
			if (result < 0) {
				outbufsize = -result;
				outbuffer = (uint8_t*) realloc(outbuffer, outbufsize);
				if (!outbuffer) {
					printf("\nError increasing sprite buffer size for sprite %d\n", spriteno);
					exit(2);
				}
			}
		} while (result < 0);
		datasize = result;

		/* Reserve enough space to avoid reallocating when appending to the image buffer. */
		std::vector<CommonPixel> imgbuffer;
		imgbuffer.reserve(static_cast<size_t>(sx) * sy);

		bool has_mask=info.depth==DEPTH_MASK||info.depth==DEPTH_8BPP;
		bool rgba=info.depth==DEPTH_MASK||info.depth==DEPTH_32BPP;
		if (HASTRANSPARENCY(info.info)) { // it's a tile
			if (grfcontversion == 2 && datasize != tilesize + SpriteInfo::Size(grfcontversion)) {
				printf("\nError: not enough data to perform tile decoding for sprite %d\n", spriteno);
				exit(2);
			}
			result = decodetile(outbuffer, sx, sy, imgbuffer, tilesize, has_mask, rgba, grfcontversion);
			if (result < 0) {
				printf("\nError: expected more data during tile decoding for sprite %d\n", spriteno);
				exit(2);
			}
		} else {
			uint8_t bytes_per_pixel=(has_mask?1:0)+(rgba?4:0);
			if (grfcontversion == 2 && datasize != (unsigned long)(sx * sy * bytes_per_pixel) + SpriteInfo::Size(grfcontversion)) {
				printf("\nError: not enough data to perform regular decoding for sprite %d\n", spriteno);
				exit(2);
			}
			result = decoderegular(outbuffer, sx, sy, imgbuffer, has_mask, rgba, grfcontversion);
		}

		if (info.depth==DEPTH_32BPP) {
			if (imgrgba == nullptr) {
				printf("\nError: cannot decode 32bpp sprites to pcx\n");
				exit(2);
			}
			writesprite(i == 0, imgrgba, writer, imgbuffer, info, spriteno);
		} else if (info.depth==DEPTH_MASK) {
			if (imgrgba == nullptr) {
				printf("\nError: cannot decode 32bpp sprites to pcx\n");
				exit(2);
			}
			info.depth=DEPTH_32BPP;
			writesprite(i == 0, imgrgba, writer, imgbuffer, info, spriteno);
			info.depth=DEPTH_MASK;
			writesprite(false, imgpal, writer, imgbuffer, info, spriteno);
		} else if (info.depth==DEPTH_8BPP) {
			writesprite(i == 0, imgpal, writer, imgbuffer, info, spriteno);
		} else {
			printf("\nError unknown sprite depth %d\n", spriteno);
			exit(2);
		}

		if (sy > maxy)
			maxy = sy;
		if (sx > maxx)
			maxx = sx;
		if (datasize > (unsigned long) maxs)
			maxs = datasize;

		free(inbuffer);
		free(outbuffer);

		if (returnpos == 0) {
			returnpos = startpos + inbufsize;
			break;
		}
	}
	fseek(grf, returnpos, SEEK_SET);
	return result;
}

static long fakecompress(const uint8_t *in, long insize, uint8_t *out, long outsize, long *compsize, int grfcontversion)
{
	long needsize = insize + ((insize + 0x7f) / 0x7f);
	if (outsize < needsize) {
		needsize += needsize / 8;
		return -needsize;
	}

	long inpos = 0, outpos = 0;
	while (inpos < insize) {
		long rest = insize - inpos;
		if (rest > 0x7f)
			rest = 0x7f;

		out[outpos++] = rest;
		memmove(&(out[outpos]), &(in[inpos]), rest);
		outpos += rest;
		inpos += rest;
	}
	if (outpos > (grfcontversion == 2 ? 1048576 : 65535)) {
		printf("\nSorry, uncompressed sprite too large\n");
		exit(2);
	}
	*compsize = outpos;

	return 1;
}

#ifdef OLDSTRATEGY
// different compression strategies for identifying repetition
static multitype strategy1(const uint8_t* data, unsigned int datasize, unsigned int datamax)
{
	int overlap;
	multitype ret;
	unsigned int ofs, foundofs = GREP_NOMATCH;

	// can only find up to 11 bits back
	if (datasize >= (1 << 11)) {
		ofs = datasize - (1 << 11) + 1;
		data+=ofs;
		datasize-=ofs;
	}
	for (overlap=MAXOVERLAP;overlap >= MINOVERLAP;overlap--) {
		// see if we can find a repetition of length overlap

		// allow overlapping memory blocks?
#if 0
		foundofs = grepmem(data, datasize+overlap-1, data+datasize, overlap, 0);
#else
		foundofs = grepmem(data, datasize, data+datasize, overlap, 0);
#endif

		if (foundofs != GREP_NOMATCH) {		// found one
			if (foundofs > datasize) {
				foundofs = GREP_NOMATCH;	// not really
				continue;
			}
			ofs = datasize - foundofs;
			if (ofs + overlap > datasize)
				overlap = datasize - ofs;
			if (datasize + overlap > datamax)
				overlap = datamax - datasize;
			break;
		}
	}

	ret.u16[0] = ofs;
	ret.u8[2] = overlap;
	ret.u8[3] = (foundofs != GREP_NOMATCH) && (overlap >= MINOVERLAP);
	return ret;
}
#endif

// use strategy from LZ77 algorithm
//
// data is the beginning of the sprite data
// datasize is how much has been processed so far, and can be used for
//	the repetition finding
// datamax is the entire size of the sprite data
static multitype strategy2(const uint8_t* data, unsigned int datasize, unsigned int datamax)
{
	unsigned int overlap = 0, newoverlap, remain, minoverlap, maxoverlap;
	multitype ret;
	int foundofs = -1;
	const uint8_t *found;

	// can only find up to 11 bits back
	if (datasize >= (1 << 11)) {
		unsigned int ofs = datasize - (1 << 11) + 1;
		data+=ofs;
		datasize-=ofs;
		datamax-=ofs;
	}

	remain = datasize;
	found = data-1;
	maxoverlap = MAXOVERLAP;

	while (overlap < maxoverlap) {

		// minoverlap is minimum overlap we need to find minus one
		minoverlap = overlap;
		if (minoverlap < MINOVERLAP-1)
			minoverlap = MINOVERLAP-1;

		if (remain <= minoverlap)
			break;		// don't have more data to find longer overlap

		int i;
		for (i=remain-minoverlap; i; i--)
			if ( *(++found) == data[datasize])
				break;

		if (!i)
			break;

		foundofs = (int) (found - data);
		remain = datasize - foundofs - 1;

		maxoverlap = datasize - foundofs;
		if (maxoverlap > MAXOVERLAP)
			maxoverlap = MAXOVERLAP;		// can't store more anyway
		if (maxoverlap > datamax - datasize)
			maxoverlap = datamax - datasize;	// can't use more

		newoverlap = 1;
		while ( (newoverlap < maxoverlap) && (found[newoverlap] == data[datasize+newoverlap]) )
			newoverlap++;

		if (newoverlap < MINOVERLAP)
			continue;

		if (newoverlap > overlap) {	// a longer chunk
			ret.u16[0] = datasize - foundofs;
			overlap = newoverlap;
		}
	}
	ret.u8[2] = overlap;
	ret.u8[3] = (overlap >= MINOVERLAP);
	return ret;
}

static long realcompress(const uint8_t *in, long insize, uint8_t *out, long outsize, long *compsize, int grfcontversion)
{
	long inpos = 0, outpos = 0;
	uint8_t *lastcodepos = out;
	multitype chunk;
	memset(chunk.u8, 0, 4);

	out[outpos++] = 1;
	out[outpos++] = in[inpos++];

	while (inpos < insize) {
		// search for where the first repetition of >= 3 chars occurs
		int overlap;
		int ofsh,ofsl;

		//	chunk = strategy1(in, inpos, insize);
		chunk = strategy2(in, inpos, insize);

		if (chunk.u8[3]) {		//  Yay! Found one!
			if (!*lastcodepos)	// there's a zero length verbatim chunk -> delete it
				outpos--;

			ofsl = chunk.u16[0] & 0xff;
			ofsh = chunk.u16[0] >> 8;
			overlap = chunk.u8[2];

			out[outpos++] = (-overlap << 3) | ofsh;
			out[outpos++] = ofsl;

			out[outpos] = 0;	// start new interim verbatim chunk
			if (*lastcodepos == 0x80)
				*lastcodepos = 0;
			lastcodepos = &(out[outpos++]);
			inpos += overlap;
		} else {	//  no we didn't. Increase length of verbatim chunk
			/* In container version 2, verbatim data of length 128 can be encoded using 0.
			 * While various GRF format specs list this already for container version 1, it is not true.
			 * See http://www.tt-forums.net/viewtopic.php?p=1051455#p1051455 for details. */
			if (*lastcodepos == (grfcontversion >= 2 ? 0x80 : 0x7f)) {	// check for maximum verbatim length
				if (*lastcodepos == 0x80)
					*lastcodepos = 0;
				lastcodepos = &(out[outpos++]);	// start new one
				*lastcodepos = 0;
			}
			(*lastcodepos)++;
			out[outpos++] = in[inpos++];
		}
		if (outpos + 2 >= outsize) {
			// buffer too small, estimate expected size
			long needed = (long) outpos * (long) insize / (long) inpos;
			needed += needed >> 3;	// add 12% extra
			return -needed;
		}
	}

	if (inpos != insize) {
		printf("\nError: compressed %ld bytes too much: %ld not %ld!",
			inpos - insize, inpos, insize);
		printf("\nLast chunk was repetition=%d, len=%d, ofs=%d\n",
			chunk.u8[3], chunk.u8[2], chunk.u16[0]);
		exit(2);
	}

	if (!*lastcodepos)
		outpos--;
	if (*lastcodepos == 0x80)
		*lastcodepos = 0;

	*compsize = outpos;

	return 1;
}

#ifdef _MSC_VER
#pragma warning(default:4701)
#endif

static long lasttilesize;

long getlasttilesize()
{
	return lasttilesize;
}

long encodetile(uint8_t **compressed_data, long *uncompressed_size, const CommonPixel *image, long imgsize, int sx, int sy, SpriteInfo inf, int docompress, int spriteno, bool has_mask, bool rgba, int grfcontversion)
{
	long tilesize = imgsize + 16L * sy;
	bool long_format = false;
	const bool long_chunk = grfcontversion == 2 && sx > 256;
	const int chunk_len = long_chunk ? 0x7FFF : 0x7F;
	const int trans_len = long_chunk ? 0xFFFF : 0xFF;

	while (1) {	// repeat in case we didn't allocate enough memory
		uint8_t *tile = (uint8_t*) malloc(tilesize);
		if (!tile) {
			printf("\nError: can't allocate %ld bytes for tile memory of sprite %d\n",
				tilesize, spriteno);
			exit(2);
		}

		long offset_size = long_format ? 4 : 2;
		long tileofs = offset_size * sy;		// first sy (int) offsets, then data

		int y;

		for (y=0; y<sy; y++) {
			int x1 = 0, x2 = 0;

			if (long_format) {
				size_t offset = y * sizeof(uint32_t);
				tile[offset++] = tileofs & 0xFF;
				tile[offset++] = (tileofs >> 8) & 0xFF;
				tile[offset++] = (tileofs >> 16) & 0xFF;
				tile[offset++] = tileofs >> 24;
			} else {
				size_t offset = y * sizeof(uint16_t);
				tile[offset++] = tileofs & 0xFF;
				tile[offset++] = tileofs >> 8;
			}
			long lastlenofs = tileofs;

			while ( (x1 < sx) && (tileofs + offset_size + sx < tilesize) ) {
				// find where next non-transparent part starts
				while ( (x1 < sx) && (image[y*sx+x1].IsTransparent(rgba)) )
					x1++;

				if (x1 < sx) {
					int len = 1;
					// ...and where it ends
					x2 = x1 + 1;
					while ( (x2 < sx) && (len < chunk_len) && (!image[y*sx+x2].IsTransparent(rgba)) ) {
						len++;
						x2++;
					}

					if (x2 > trans_len) { // chunk extends past the 255-wall; encode the remainder of the line
						if (x1 > trans_len) // chunk cannot start after 255; move it back
							x1 = trans_len;
						x2 = sx;
						while ( (image[y*sx+x2-1].IsTransparent(rgba)) )
							x2--;
						len = x2 - x1;
						if (len > chunk_len) { // chunk is too long
							if (x1 < trans_len) {  // first encode the part before the wall
								len = trans_len - x1;
								x2 = trans_len;
							} else { // chunk starts at wall, abort
								printf("Error: Sprite %d is too wide to use tile encoding.\n", spriteno);
								exit(2);
							}
						}
					}

					lastlenofs = tileofs;
					if (long_chunk) {
						tile[tileofs++] = len & 0xFF;
						tile[tileofs++] = len >> 8;
						tile[tileofs++] = x1 & 0xFF;
						tile[tileofs++] = x1 >> 8;
					} else {
						tile[tileofs++] = len;
						tile[tileofs++] = x1;
					}
					uint8_t *buffer = tile + tileofs;
					for (int i = 0; i < len; i++) {
						buffer = image[y*sx+x1+i].Encode(buffer, has_mask, rgba);
					}
					tileofs += buffer - (tile + tileofs);
				} else {	// transparent to end of line
					if (x2 == 0) {	// totally empty line
						tile[tileofs++] = 0;
						tile[tileofs++] = 0;
						if (long_chunk) {
							tile[tileofs++] = 0;
							tile[tileofs++] = 0;
						}
					}
					x2 = x1;
				}
				x1 = x2;
			}
			tile[lastlenofs + (long_chunk ? 1 : 0)] |= 0x80;
			if (tileofs + offset_size + sx >= tilesize)
				break;
		}

		if (tileofs + offset_size + sx >= tilesize) {
			// tile didn't hold all data, estimate real size
			// and enlarge it
			free(tile);
			long imgofs = y*sx + 1L;
			tilesize = tilesize * imgsize / imgofs;
			tilesize += (tilesize >> 3) + 16L;
			continue;
		}

		if (!long_format && tileofs >= 65536) {
			if (grfcontversion == 1) {
				printf("Error: Sprite %d is too big to use tile encoding.\n", spriteno);
				exit(2);
			}
			free(tile);
			long_format = true;
			continue;
		}

		lasttilesize = tileofs;

		*uncompressed_size = tileofs;
		int result = encoderegular(compressed_data, tile, tileofs, inf, docompress, spriteno, grfcontversion);
		free(tile);
		return result;
	}
}

long encoderegular(uint8_t **compressed_data, const uint8_t *image, long imgsize, SpriteInfo inf, int docompress, int spriteno, int grfcontversion)
{
	const int infobytes = SpriteInfo::Size(grfcontversion);
	long compsize = imgsize + 24 + infobytes, uncompsize = compsize + infobytes;
	unsigned int size;

	uint8_t *compr = (uint8_t*) malloc(compsize);
	uint8_t *uncomp = (uint8_t*) malloc(uncompsize);
	if (!compr || !uncomp) {
		printf("\nError: can't allocate %ld bytes for compressed buffer while encoding sprite %d\n",
			compsize + uncompsize, spriteno);
		exit(2);
	}

	long result;
	long realcompsize = 0;
	while (1) {
		inf.writetobuffer(compr, grfcontversion);
		if (docompress)
			result = realcompress(image, imgsize, compr+infobytes, compsize-infobytes, &realcompsize, grfcontversion);
		else
			result = fakecompress(image, imgsize, compr+infobytes, compsize-infobytes, &realcompsize, grfcontversion);

		if (grfcontversion == 2 || SIZEISCOMPRESSED(inf.info))	// write compressed size
			size = realcompsize + infobytes;
		else
			size = imgsize + infobytes;

		if (result > 0) {
			do {	// everything was good

				// check that the compression is correct, by uncompressing again
				unsigned long insize = realcompsize + infobytes;
				result = uncompress(size, compr, &insize, uncomp, uncompsize, spriteno, grfcontversion);
				if (result < 0) {
					uncompsize = -result;
					uncomp = (uint8_t*) realloc(uncomp, uncompsize);
					if (!uncomp) {
						printf("\nError increasing sprite buffer size for sprite %d\n", spriteno);
						exit(2);
					}
				}
				// and verifying
				if ((result-imgsize-infobytes) || memcmp(uncomp+infobytes, image, imgsize)) {
					printf("\nError: invalid compression of sprite %d, ", spriteno);
					if (result-imgsize-infobytes)
						printf("length diff %ld, ", result-imgsize-infobytes);
					else {
						int i;
						for (i=0; uncomp[i+infobytes]==image[i]; i++) {}
						printf("data diff at %d of %ld bytes, ", i, imgsize);
					}
					if (docompress) {
						puts("trying without it for this sprite\n");
						docompress = 0;
					} else {
						printf("even uncompressed, aborting.\n");
						exit(2);
					}
					result = 0;
				}
			} while (result < 0);
			if (result)
				break;
		} else if (result < 0) {	// buffer was too small
			compsize = -result;
			compr = (uint8_t*) realloc(compr, compsize);
			if (!compr) {
				printf("\nError: can't allocate %ld bytes for compressed buffer of sprite %d\n",
					compsize, spriteno);
				exit(2);
			}
		} else {
			printf("\nError: unknown error while compressing sprite %d\n", spriteno);
			exit(2);
		}
	}

	*compressed_data = compr;
	free(uncomp);

	return realcompsize;
}

void writesprite(FILE *grf, const uint8_t *compressed_data, int compressed_size, int uncompressed_size, SpriteInfo inf, int spriteno, int grfcontversion)
{
	const int infobytes = SpriteInfo::Size(grfcontversion);
	static const char *action = "writing real sprite";
	int size;
	if (grfcontversion == 2 || SIZEISCOMPRESSED(inf.info))	// write compressed size
		size = compressed_size + infobytes;
	else
		size = uncompressed_size + infobytes;
	if (grfcontversion == 2) {
		writedword(action, spriteno + 1, grf);
		if (HASTRANSPARENCY(inf.info)) size += 4;
	}
	writespritesize(action, size, grfcontversion, grf);
	cfwrite(action, compressed_data, 1, infobytes, grf);
	if (grfcontversion == 2 && HASTRANSPARENCY(inf.info)) {
		writedword(action, uncompressed_size, grf);
	}
	cfwrite(action, compressed_data + infobytes, 1, compressed_size, grf);
}

void writespritesize(const char *action, unsigned int spritesize, int grfcontversion, FILE *grf)
{
	if (grfcontversion == 2) {
		writedword(action, spritesize, grf);
	} else {
		writeword(action, spritesize, grf);
	}
}

void writeword(const char *action, unsigned int value, FILE *grf)
{
	uint16_t le_value = BE_SWAP16(value);
	cfwrite(action, &le_value, 1, 2, grf);
}

void writedword(const char *action, unsigned int value, FILE *grf)
{
	uint32_t le_value = BE_SWAP32(value);
	cfwrite(action, &le_value, 1, 4, grf);
}

unsigned int readspritesize(const char *action, int grfcontversion, FILE *grf)
{
	return grfcontversion == 2 ? readdword(action, grf) : readword(action, grf);
}

uint16_t readword(const char *action, FILE *grf)
{
	uint16_t le_value;
	cfread(action, &le_value, 1, 2, grf);
	return BE_SWAP16(le_value);
}

uint32_t readdword(const char *action, FILE *grf)
{
	uint32_t le_value;
	cfread(action, &le_value, 1, 4, grf);
	return BE_SWAP32(le_value);
}
