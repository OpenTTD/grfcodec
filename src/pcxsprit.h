#ifndef _PCXSPRIT_H
#define _PCXSPRIT_H


#include "pcxfile.h"
#include "sprites.h"

class pcxwrite : public pcxfile, public spritestorage {
public:
	pcxwrite(std::unique_ptr<multifile> &&mfile);
	pcxwrite(const pcxwrite &) = delete;
	pcxwrite &operator=(const pcxwrite &) = delete;

	void filedone(bool final) override;
	void filestart(bool paletted) override;

	void newsprite() override { spriteno++; }
	void startsubimage(int x, int y, int sx, int sy) override;
	void setline(std::span<CommonPixel> band) override;

	void setsize(int sx, int sy) override { startsubimage(-1, -1, sx, sy); }
	int curspritex() override { return subimagex(); }
	int curspritey() override { return subimagey(); }
	const char *filename() override { return pcxfile::filename(); }
	void newrow() override { newline(); }
	void nextpixel(CommonPixel colour) override { streamputpixel(colour); }
	void spritedone() override {}
	void spritedone(int sx, int sy) override;


	void writeheader();
	void writepal();

	void setcolours(uint8_t bg, uint8_t bord, int skip);
	void setpalette(const uint8_t *palette);
	//void setpalette(FILE *palfile);

protected:
	const uint8_t *palette;
	CommonPixel background;

private:
	void showspriteno();

	CommonPixel border;
	int borderskip, spriteno, lastdigitx;
};

class pcxread : public pcxfile {
	public:
	pcxread(std::unique_ptr<singlefile> &&mfile);
	pcxread(const pcxread &) = delete;
	pcxread &operator=(const pcxread &) = delete;

	void filestart(bool paletted) override;

	void startsubimage(int x, int y, int sx, int sy) override;
	void setline(std::span<CommonPixel> band) override;

	void readheader();

private:
	std::unique_ptr<multifile> mfile;
};

#endif /* _PCXSPRIT_H */
