#ifndef _PNGSPRIT_H
#define _PNGSPRIT_H
#ifdef WITH_PNG

#include "pcxsprit.h"
#include <png.h>
#include <vector>

class pngwrite: public pcxwrite {
	public:
	pngwrite(std::unique_ptr<multifile> &&mfile, bool paletted);
	pngwrite(const pngwrite &) = delete;
	pngwrite &operator=(const pngwrite &) = delete;
	~pngwrite() override;

	void filestart(bool) override;
	void filedone(bool final) override;

	protected:
	void encodebytes(const CommonPixel &pixel, int num) override;
	void encodebytes(std::span<const CommonPixel> band) override;

	private:
	png_struct *png;
	png_info *info;
	std::vector<uint8_t> cache;
};

class pngread: public pcxread {
	public:
	pngread(std::unique_ptr<singlefile> &&mfile);
	pngread(const pngread &) = delete;
	pngread &operator=(const pngread &) = delete;
	~pngread() override;

	void filestart(bool paletted) override;
	void setline(std::span<CommonPixel> band) override;

	private:
	std::unique_ptr<multifile> mfile;
	png_struct *png;
	png_info *info;
	bool paletted;

	uint8_t *line_buffer;
	uint8_t **whole_image;
	uint read_row;
};

#endif /* WITH_PNG */
#endif /* _PNGSPRIT_H */
