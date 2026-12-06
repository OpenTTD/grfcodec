#ifndef _PCXFILE_H
#define _PCXFILE_H

/*****************************************\
*                                         *
* PCXFILE.H - A class to combine several  *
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

#include <memory>
#include <stdlib.h>
#include <stdio.h>
#include <string.h>

#include "typesize.h"
#include "file.h"

/** Definition of a common pixel in GRFCodec's realm. */
struct CommonPixel {
	uint8_t r; ///< Red-channel
	uint8_t g; ///< Green-channel
	uint8_t b; ///< Blue-channel
	uint8_t a; ///< Alpha-channel
	uint8_t m; ///< Remap-channel

	explicit CommonPixel(uint8_t r = 0, uint8_t g = 0, uint8_t b = 0, uint8_t a = 0, uint8_t m = 0) : r(r), g(g), b(b), a(a), m(m) {}

	bool IsTransparent(bool rgba) const
	{
		return rgba ? this->a == 0 : this->m == 0;
	}

	uint8_t *Encode(uint8_t *buffer, bool has_mask, bool rgba) const
	{
		if (rgba) {
			*buffer++ = this->r;
			*buffer++ = this->g;
			*buffer++ = this->b;
			*buffer++ = this->a;
		}
		if (has_mask) *buffer++ = this->m;
		return buffer;
	}

	const uint8_t *Decode(const uint8_t *buffer, bool has_mask, bool rgba)
	{
		if (rgba) {
			this->r = *buffer++;
			this->g = *buffer++;
			this->b = *buffer++;
			this->a = *buffer++;
		}
		if (has_mask) this->m = *buffer++;
		return buffer;
	}

	void MakeTransparent()
	{
		this->r = 0;
		this->g = 0;
		this->b = 0;
		this->a = 0;
		this->m = 0;
	}
};

struct pcxheader {
	uint8_t manuf; // 10
	uint8_t version; // 5
	uint8_t encoding; // 1
	uint8_t bpp; // 1, 2, 4 or 8 (per plane)
	uint16_t window[4]; // x1,y1,x2,x2
	uint16_t dpi[2]; // x,y
	uint8_t cmap[48]; // colormap
	uint8_t reserved; // 0
	uint8_t nplanes;
	int16_t bpl; // bytes per line (per plane)
	int16_t palinfo; // 1=colour
	int16_t screen[2]; // x,y
	uint8_t filler[54];
};

class pcxfile {
	public:
	virtual ~pcxfile();

	virtual const char *filename() { return mfile->filename(); };
	virtual FILE *getnextfile() { return mfile->nextfile(); };
	virtual FILE *getcurfile() { return mfile->curfile(); };
	virtual void filedone(int /*final*/) { };
	virtual void filestart(bool)
		{ fseek(curfile, sizeof(header), SEEK_SET); };

	void setfile(std::unique_ptr<multifile> &&mfile);

	void newfile(bool paletted, int sx);
	void newheader(int sx);
	void startimage(bool paletted, int sx, int sy, int bandx, int bandy);
	void alloclines(int newlines);
	void expirelines(int oldlines);
	void initline(int y);
	virtual void setline(CommonPixel* /*band*/) { };
	void endimage();

	virtual void startsubimage(int /*x*/, int /*y*/, int /*sx*/, int /*sy*/) { };
	void newline();
	void streamputpixel(CommonPixel colour);
	void streamputpixel(CommonPixel *buffer, unsigned long datasize);
private:
	CommonPixel streamgetpixel();
public:
	void streamgetpixel(CommonPixel *buffer, unsigned long datasize);

	void installreadmap(int *map);
	void installwritemap(int *map);

	void putpixel(int x, int y, CommonPixel colour);
	//uint8_t getpixel(int x, int y);
	int  subimagex()
		{ return subx + dx; }
	int  subimagey()
		{ return totaly + dy; }
	void endsubimage();

	const char *getdirectory() { return mfile->getdirectory(); };

	void be_swapheader(pcxheader& header);

	protected:
	pcxfile();

	void newband();

	void startdecoding();
	void startencoding();
	virtual void encodebytes(const CommonPixel &pixel, int num);
	virtual void encodebytes(const CommonPixel *buffer, int num);
	void decodebytes(CommonPixel buffer[], int num);
	void endencoding();

	int subofsx(int x, int checkbound);
	int subofsy(int y, int checkbound);

	FILE *curfile;
	pcxheader header;
	int sx, sy,			// size of the PCX image
	    subx,			// current subimage x offset
	    px, py,			// subimage size x, y
	    cx, cy,			// subimage stream ptr x, y
	    dx, dy,			// subimage pos x, y (rel to subx, 0)
	    bandx, bandy, thisbandy,	// default band x, y, current band y
	    totaly;			// total lines written so far
	int bandlines;
	int codecing;
	bool paletted;
	class colourmap{
	public:
		colourmap():map(new int[256]),deletemap(true){
			for(int i=0;i<256;i++)
				map[i]=i;
		}
		~colourmap(){
			if(deletemap) delete[] map;
		}
		const colourmap&operator=(int*p){
			if(deletemap) delete map;
			deletemap=false;
			map=p;
			return*this;
		}
		int operator[](int x){return map[x];}
	private:
		int*map;
		bool deletemap;
		void operator=(const colourmap&);// Not assignable
		colourmap(const colourmap&);// not copyable
	} getcolourmap, putcolourmap;

	CommonPixel **band;

	private:

	std::unique_ptr<multifile> mfile;

	uint8_t last;
	uint8_t run;
};


#endif /* _PCXFILE_H */
