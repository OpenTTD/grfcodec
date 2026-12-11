#ifndef _FILE_H
#define _FILE_H

/*****************************************\
*                                         *
* FILE.H - Classes for image file		  *
*		  processing					  *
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


class multifile {
	public:
	multifile() {};
	virtual ~multifile() {};
	virtual FILE *curfile()  { return nullptr; };
	virtual FILE *nextfile() { return nullptr; };
	virtual const char *filename() { return nullptr; };
	virtual const char *getdirectory() { return nullptr; };
};

class singlefile : public multifile {
	public:
	singlefile(const char *filename, const char *mode, const char *dir);
	virtual ~singlefile();

	void setfile(FILE *file);

	FILE *curfile() override { return thefile; };
	const char *filename() override { return thefilename; };
	const char *getdirectory() override { return directory; };

	private:
	char *thefilename, *directory;
	FILE *thefile;
	int autoclose;
};

#endif /* _FILE_H */
