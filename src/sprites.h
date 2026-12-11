#ifndef _SPRITES_H
#define _SPRITES_H

/*****************************************\
*                                         *
* SPRITES.H - A couple of routines to     *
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

#include <stdio.h>
#include <stdarg.h>
#include <string>


#define ZOOM_LEVELS (6)
extern const char *zoom_levels[ZOOM_LEVELS];

#define DEPTHS (3)
extern const char *depths[DEPTHS];

static const int DEPTH_8BPP  = 0;
static const int DEPTH_32BPP = 1;
static const int DEPTH_MASK  = 2;

#include "pcxfile.h"
#include "typesize.h"

// Define some of the bits in SpriteInfo::info
#define DONOTCROP(info) (info & 64)
#define ISRTL(info) (info & 16)
#define HASTRANSPARENCY(info) (info & 8)
#define SIZEISCOMPRESSED(info) (info & 2)


// minimum and maximum overlap to search for in the compression routines
#define MINOVERLAP 3
#define MAXOVERLAP 15	// must be <= 15 b/o how it's encoded

/** Information about a single sprite. */
struct SpriteInfo {
	uint8_t info;  ///< Info byte; bit 1: size is compressed size, bit 3: tile transparancy, value 0xFF: special sprite.
	uint8_t depth; ///< The "depth" of the image.
	uint8_t zoom;  ///< The zoom level.
	uint16_t ydim; ///< Number of lines in the sprite.
	uint16_t xdim; ///< Number of columns in the sprite.
	int16_t xrel; ///< Horizontal offset
	int16_t yrel; ///< Vertical offset

	std::string name;
	int xpos,ypos,imgsize;
	bool forcereopen;

	void writetobuffer(uint8_t *buffer, int grfcontversion) const;
	void readfromfile(const char *action, int grfcontversion, FILE *grf, int spriteno);
	static int Size(int grfcontversion) { return grfcontversion == 2 ? 10 : 8; }
};

class spriteinfowriter {
public:
	virtual ~spriteinfowriter() = default;
	virtual void addsprite(bool /* first */, const char * /* filename */, int /* y */, int /*x*/, const SpriteInfo & /*info*/) { };
	virtual void adddata(uint /*size*/, uint8_t * /*data*/) { };
};

class spritestorage {
public:
	virtual ~spritestorage() = default;
	virtual void newsprite() {}
	virtual void setsize(int /*sx*/, int /*sy*/) {}
	virtual int  curspritex() {return 0;}
	virtual int  curspritey() {return 0;}
	virtual const char *filename(){return nullptr;}
	virtual void newrow() {}
	virtual void nextpixel(CommonPixel /*colour*/) {}
	virtual void spritedone(int /*sx*/, int /*sy*/) {}
	virtual void spritedone() {};
};


extern int maxx, maxy, maxs;

int decodesprite(FILE *grf, spritestorage *imgpal, spritestorage *imgrgba, spriteinfowriter *writer, int spriteno, int grfcontversion);

long getlasttilesize();
long encodetile(uint8_t **compressed_data, long *uncompressed_size, const CommonPixel *image, long imgsize, int sx, int sy, const SpriteInfo &inf, int docompress, int spriteno, bool has_mask, bool rgba, int grfcontversion);
long encoderegular(uint8_t **compressed_data, const uint8_t *image, long imgsize, const SpriteInfo &inf, int docompress, int spriteno, int grfcontversion);
void writesprite(FILE *grf, const uint8_t *compressed_data, int compressed_size, int uncompressed_size, const SpriteInfo &inf, int spriteno, int grfcontversion);
void writespritesize(const char *action, unsigned int spritesize, int grfcontversion, FILE *grf);
void writeword(const char *action, unsigned int value, FILE *grf);
void writedword(const char *action, unsigned int value, FILE *grf);

unsigned int readspritesize(const char *action, int grfcontversion, FILE *grf);
uint16_t readword(const char *action, FILE *grf);
uint32_t readdword(const char *action, FILE *grf);

#endif /* _SPRITES_H */
