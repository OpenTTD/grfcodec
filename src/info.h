#ifndef _INFO_H
#define _INFO_H


#include <stdio.h>
#include <string>
#include <memory>

#include "colourmap.h"
#include "pcxsprit.h"
#include "pngsprit.h"
#include "sprites.h"
#include "nfosprite.h"

class inforeader {
	public:
	inforeader(char *nf, int grfcontversion);
	const Sprite&operator[](int x)const{return *(nfofile[x]);}
	int size()const{return nfofile.size();}

	void installmap(const ColourMap &map);

	long imgsize;
	int sx, sy;
	SpriteInfo inf;
	void PrepareReal(const SpriteInfo &info);
	int getsprite(CommonPixel *sprite);

	std::vector<std::unique_ptr<pcxread>> imgfiles; ///< Image files that have been opened, most recently used at the front.
	pcxread *imgfile = nullptr; // Currently active image file, owned by imgfiles.

	protected:

	std::string imgname;
	const ColourMap *colourmap = &default_colourmap;
	std::vector<std::unique_ptr<Sprite>> nfofile;
private:
	std::unique_ptr<pcxread> MakeReader()const;
};

struct Box {
	enum boxtype {issprite, isspriteextension, isdata};
	Box(boxtype type) : type(type) {}
	virtual ~Box() {}
	boxtype type;
};

struct BoxData : Box {
	BoxData(uint size, uint8_t *data) : Box(isdata), size(size), data(data) {}
	uint size;
	uint8_t *data;
};

struct BoxSprite : Box {
	BoxSprite(bool first, const char *filename, int x, int y, const SpriteInfo &info) : Box(first ? issprite : isspriteextension), filename(strdup(filename)), x(x), y(y), info(info) {}
	~BoxSprite() { free(filename); }
	char *filename;
	int x;
	int y;
	SpriteInfo info;
};

class infowriter : public spriteinfowriter {
	public:
	infowriter(FILE *info, int useplaintext, const char *directory);

	void flush();
	void addsprite(bool first, const char *filename, int x, int y, const SpriteInfo &info) override;
	void adddata(uint size, uint8_t *data) override;

	void done(int count);

	private:
	FILE *info;
	const char *directory;
	std::vector<std::unique_ptr<Box>> boxes;

	int spriteno = 0;
	int useplaintext;
};

#endif /* _INFO_H */
