/*
 * renum.cpp
 * Renumbers and lints an NFO file specified on the commandline or piped
 * in via standard input.
 *
 * Return values:
 * See README[.txt]
 *
 * Copyright 2004-2007,2009 by Dale McCoy.
 * dalestan@gmail.com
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

#include <algorithm>
#include <iostream>
#include <string>
#include <sstream>
#include <iomanip>
#include <fstream>
#include <cerrno>
#include <cassert>
#include <cstdlib>
#include <getopt.h>
#include <set>

#ifdef __MINGW32__
	#include <io.h>
	#define isatty _isatty
#elif defined(_MSC_VER)
	#include <io.h>
	#include <direct.h>
	#define F_OK 0
	#define isatty _isatty
#else
	#include <unistd.h>
#endif//_MSC_VER


#include "getopt.h"
#include "globals.h"
#include "inlines.h"
#include "sanity.h"
#include "command.h"
#include "messages.h"
#include "inject.h"
#include "pseudo.h"
#include "help.h"
#ifdef _WIN32
#   include "win32.h"
#endif

#include "mapescapes.h"
#include "data.h"

#ifndef _MSC_VER
//Cygwin's GCC #defines __cdecl, but other GCCs do not
//#undef it to prevent GCC from warning on the #define,
//then #define it to prevent errors on main's definition.
#undef __cdecl
#define __cdecl
#endif

struct RealSpriteFormat{
	bool rtl;
	bool bpp32;
	int zoom;

	bool operator<(const RealSpriteFormat&other)const{
		if (rtl != other.rtl) return other.rtl;
		if (bpp32 != other.bpp32) return other.bpp32;
		return zoom < other.zoom;
	}
};

struct RealSpriteState {
	std::set<RealSpriteFormat> present;
	bool mask_allowed;

	void Reset(){
		present.clear();
		mask_allowed = false;
	}
};

int process_file(std::istream&);
void output_buffer(const std::string&,bool,int);
bool verify_real(std::string&,RealSpriteState&);

static int _retval=EOK;
static int _force=0;
bool _interactive;

void SetCode(int x){_retval=std::max(_retval,x);}
void doexit(){exit(_retval);}

//The VS project file specifies __stdcall as the default convention,
//so main must be explicitly __cdecl'd
int __cdecl main(const int argc,char**argv){
	std::string infilename,outfilename,bakfilename,basename;
	int result,longind,opt=0,replace=1;
	static const option optlist[]={
		/* Command-line only options */
		{"auto-correct",no_argument,nullptr,'a'},
		{"comments",required_argument,nullptr,'c'},
		{"data",optional_argument,nullptr,'D'},
		{"force",no_argument,&_force,1},
		{"help",no_argument,nullptr,'h'},
		{"keep-old",no_argument,&replace,0},
		{"lock",no_argument,nullptr,256},
		{"no-replace",no_argument,&replace,0},
		{"silent",no_argument,nullptr,'s'},
		{"version",no_argument,nullptr,'v'},
		{"write-data",no_argument,nullptr,257},

		/* Switches also available via @@ in the .nfo */
		{"beautify",required_argument,nullptr,'b'},
		{"diff",no_argument,nullptr,'d'},
		{"extentions",required_argument,nullptr,'e'}, // used to enable non-official nfo features. currently none.
		{"let",required_argument,nullptr,'L'},
		{"lint",optional_argument,nullptr,'l'},
		{"preserve-messages",no_argument,nullptr,'P'},
		{"real-sprites",required_argument,nullptr,'r'},
		{"use-old-nums",required_argument,nullptr,'o'},
		{"warning-disable",required_argument,nullptr,'w'},
		{"warning-enable",required_argument,nullptr,'W'},
		{nullptr,0,0,0}
	};
	_interactive = (isatty(fileno(stdout)) != 0);
	bool seen_startup_message = false;
	pOut=argc==1?&std::cerr:&std::cout;
	std::ifstream fin;
	std::ofstream fout;
	while(argc>1){
		if(opt!=EOF)opt=getopt_long(argc,argv,"ac:D::fhksv" "b:de:L:l:pr:o:w:W:",optlist,&longind);
		switch(opt){
		case 0:
			continue;

		case 257: /* --write-data */
			for (int i = 0; i < FILES_MAX; i++) {
				FILE *pFile = _myfopen((files)i, true);
				fclose(pFile);
			}
			continue;

		case 's':
			_interactive = false;
			continue;

		case 'v':
			IssueMessage(0,STARTUP);
			return 0;

		case 'D':
			if(optarg)datadir=optarg;
			dosleep=false;
			continue;

		case 'k':
			replace = 0;
			continue;

		case 'c':
			switch(*optarg){
				case '#': COMMENT_PREFIX = "#"; break;
				case ';': COMMENT_PREFIX = ";"; break;
				case '/': COMMENT_PREFIX = "//"; break;
			}
			continue;

		case 'h':
			IssueMessage(0,STARTUP);
			ShowHelp();
			return 0;

		case 'f':
			_force=1;
			continue;

		case 'a':
			_autocorrect++;
			if(!GetState(BEAUTIFY)){
				optarg = const_cast<char *>("convertonly+");
				CLCommand('b');
			}
			continue;

		case EOF:
			if(optind==argc)doexit();
			basename=argv[optind++];break;

		case '?':
			ShowHelp();
			exit(1);

		default:
			if(!CLCommand(opt))
				IssueMessage(0,BAD_CL_ARG,opt,optarg);
			continue;
		}

		if (!seen_startup_message && _interactive) {
			seen_startup_message = true;
			IssueMessage(0,STARTUP);
		}
		pNfo=&fout;
		bakfilename=basename+bak_ext;
		fin.open((infilename=basename).c_str());
		if(!fin.is_open()){
			fin.open((infilename=basename+nfo_ext).c_str());
			bakfilename=basename+nfo_ext+bak_ext;
		}
		if(fin.is_open()){
			fout.open((outfilename=(replace?basename+new_ext:basename+new_ext+nfo_ext)).c_str());
		}else{
			bakfilename=dirname+(basename+bak_ext);
			fin.open((infilename=dirname+basename).c_str());
			if(!fin.is_open()){
				bakfilename=dirname+(basename+nfo_ext+bak_ext);
				fin.open((infilename=dirname+basename+nfo_ext).c_str());
			}
			if(fin.is_open()){
				fout.open((outfilename=dirname+(replace?basename+new_ext:basename+new_ext+nfo_ext)).c_str());
			}else{
				IssueMessage(0,NO_INPUT_FILE,basename.c_str());
				SetCode(EFILE);
				continue;
			}
		}
		if(!fout.is_open()){
			IssueMessage(0,NO_OUTPUT_FILE,outfilename.c_str(),basename.c_str());
			SetCode(EFILE);
			fin.close();
			fout.clear();
			continue;
		}
		fin.clear();
		reset_sanity();
		reset_commands();
		_grfver=_act14_pal=0;
		if (_interactive) IssueMessage(0,PROCESSING_FILE,basename.c_str());
		result=process_file(fin);
		fin.close();
		fout.close();
		if(result){
#if defined(_MSC_VER) && (_MSC_VER >= 1400)
// unlink is deprecated in MSVS 8.0+
			_unlink(outfilename.c_str());
#else
			unlink(outfilename.c_str());
#endif
		}else if(replace){
			if(rename(infilename.c_str(),bakfilename.c_str())&&errno==EEXIST){
#if defined(_MSC_VER) && (_MSC_VER >= 1400)
// unlink is deprecated in MSVS 8.0+
				if(_unlink(infilename.c_str()))
#else
				if(unlink(infilename.c_str()))
#endif
				{
					IssueMessage(0,DELETE_FAILED,infilename.c_str(),errno);
					perror(nullptr);
					SetCode(EFILE);
				}
			}
			if(rename(outfilename.c_str(),infilename.c_str())){
				IssueMessage(0,REPLACE_FAILED,infilename.c_str(),outfilename.c_str(),errno);
				perror(nullptr);
				SetCode(EFILE);
			}
		}
		if (_interactive) IssueMessage(0,PROCESSING_COMPLETE);
	}
	pNfo=&std::cout;
	IssueMessage(0,PROCESSING);
	process_file(std::cin);
	IssueMessage(0,PROCESSING_COMPLETE);
	return _retval;
}

#define flush_buffer()\
	if(true) {\
		if(buffer!="") {\
			output_buffer(buffer,isPatch,oldspritenum);\
			buffer="";\
		}\
		oldspritenum=temp;\
	} else\
		(void(0))

#define SetVersion(x)\
	(NFOversion=std::max((x),NFOversion))

static bool hasHeader;
int NFOversion;

bool TrySetVersion(int x){
	if(hasHeader&&NFOversion>=x)return true;
	if(hasHeader&&NFOversion<=6&&x>=7)return false;
	SetVersion(x);
	return true;
}

std::string smash(const std::string&,int&);

int process_file(std::istream&in){
	NFOversion=4;
	std::string sprite,datapart,buffer;
	inject_into(in);
	nfo_escapes.clear();
	std::vector<std::string> extra_lines;

	if(std::string(" \t\n*0123456789/;#*").find((char)in.peek())==NPOS){
		IssueMessage(0,APPARENTLY_NOT_NFO);
		if(!_force){
			IssueMessage(0,SKIPPING_FILE);
			SetCode(EPARSE);
			return-1;
		}
	}

//This section is a rewrite of lines 35-50 or thereabouts of info.cc
//from grfcodec: http://www.ttdpatch.net/grfcodec
//grfcodec is Copyright 2000-2003 Josef Drexler
	getline(in,sprite);//Info header or first sprite
	hasHeader=false;
	if (sprite.substr(0,3)=="// "){
		hasHeader=true;
		getline(in,sprite);//Info version (first sprite for ancient NFO versions)
		if(sscanf(sprite.c_str(),"// (Info version %d)",&NFOversion)){
			if((NFOversion<4||NFOversion>7)&&NFOversion!=32){
				IssueMessage(0,UNKNOWN_VERSION,NFOversion);
				if(NFOversion>7){
					IssueMessage(0,SKIPPING_FILE);
					SetCode(EPARSE);
					return-1;
				}
				IssueMessage(0,PARSING_FILE);
			}
			if(NFOversion>2)
				getline(in,sprite);//Format line
			if (NFOversion>6) {
				while (strncmp(sprite.c_str(), "// Format: ", 11)) {
					if (!strncmp(sprite.c_str(), "// Escapes: ", 12)) {	// Actually, that was an escapes line. Read it.
						std::istringstream esc(sprite);
						std::string str;
						int byte = 0;
						esc.ignore(12);
						while (esc>>str)
							if (str == "=") byte--;
							else if (str[0] == '@')
								byte = strtol(str.c_str()+1,nullptr,16);
							else {
								InsertEscape(str, byte++);
							}
					} else if (strncmp(sprite.c_str(), "// ",3)) { // EEEP! No "Format:" line in this file!
						IssueMessage(0, APPARENTLY_NOT_NFO);
						SetCode(EPARSE);
						return -1;
					} else extra_lines.push_back(sprite); // store unknown lines

					getline(in,sprite);	// Try again to skip "Format: " line
				}
				// Now remove all defaults. This serves two purposes:
				// 1) Prevent incorrectly specified defaults from causing problems later.
				// 2) Allow the beautifier to select custom escapes over built-ins.
				for (const esc& e : escapes) {
					RemoveEscape(e.str + 1);
				}
			}
		}else{
			IssueMessage(0,UNKNOWN_VERSION,1);
			IssueMessage(0,PARSING_FILE);
		}
		getline(in,sprite);//first sprite
	}


	int temp=-1,size,oldspritenum=-1;
	_spritenum=(unsigned)-1;
	RealSpriteState realsprite_state;
	std::string::size_type firstnotpseudo;
	bool isPatch=false;
	std::ostringstream outbuffer;
	std::ostream*real_out=pNfo;
	pNfo=&outbuffer;
	SetVersion(4);
	AutoConsoleMessages();
	while(true){
		//IssueMessage(0,SPRITE,spritenum+1,sprite.c_str());
		std::istringstream spritestream(sprite);
		eat_white(spritestream);
		if(spritestream.peek()==EOF) {
            buffer+='\n';
		} else if(is_comment(spritestream)){
			if(is_command(sprite)) {
				flush_buffer();
            }
			if(parse_comment(sprite)) {
				buffer+=sprite+'\n';
            }
		} else {//sprite
			if(!eat_white(spritestream>>temp)){
				spritestream.clear();
				temp=-1;
			}
			if(spritestream.peek()=='*'){
				realsprite_state.Reset();
				if(spritestream.ignore().peek()=='*'){
					SetVersion(6);
					getline(eat_white(spritestream.ignore()),datapart);
					flush_buffer();
					if(isPatch) {
						check_sprite(INCLUDE);
					} else {
						IssueMessage(ERROR,UNEXPECTED,BIN_INCLUDE);
					}
					_spritenum++;
					(*pNfo)<<std::setw(5)<<spritenum()<<" **\t "<<datapart<<'\n';
				}else{
					(spritestream>>size).clear();
					eat_white(spritestream);
					flush_buffer();
					if(_spritenum==(uint)-1){
						isPatch=true;
						if(size!=4 && size!=0)
							outbuffer<<COMMENT_PREFIX<<sprite<<std::endl;
						_spritenum=0;
					}else{
						getline(spritestream,buffer);
						buffer+='\n';
					}
				}
			}else if(NFOversion>=32&&spritestream.peek()=='|'){
				eat_white(spritestream.ignore());
				getline(spritestream,datapart);
				if(realsprite_state.present.empty()){
					IssueMessage(0,NOT_IN_REALSPRITE,_spritenum+1);
					buffer+="//"+sprite+'\n';
				}else{
					if(verify_real(datapart,realsprite_state)){
						flush_buffer();
						(*pNfo)<<"    | "<<datapart<<std::endl;
					}else{
						buffer+="//"+sprite+'\n';
						SetCode(EPARSE);
						IssueMessage(0,PARTIAL_PARSE_FAILURE,_spritenum);
					}
				}
			}else{
				getline(spritestream,datapart);
				firstnotpseudo=datapart.find_first_not_of(VALID_PSEUDO);
				if(!spritestream || firstnotpseudo==NPOS
							|| datapart[firstnotpseudo]=='"'
							|| (datapart[firstnotpseudo]=='\\'?TrySetVersion(7):false)
							|| is_comment(datapart,firstnotpseudo)) {
					if(PseudoSprite::MayBeSprite(buffer)) {
						buffer+=sprite+'\n';
					} else {
						IssueMessage(0,NOT_IN_SPRITE,_spritenum+1);
						buffer+="//"+sprite+'\n';
					}
				}else{
					_spritenum++;
					realsprite_state.Reset();
					if(verify_real(datapart,realsprite_state)){
						_spritenum--;
						flush_buffer();
						_spritenum++;
						if(isPatch)check_sprite(REAL);
						(*pNfo)<<std::setw(5)<<spritenum()<<' '<<datapart<<std::endl;
					}else{
						buffer+="//"+sprite+'\n';
						SetCode(EPARSE);
						IssueMessage(0,PARTIAL_PARSE_FAILURE,_spritenum--);
					}
				}
			}
		}
		if(peek(in)==EOF){
			flush_buffer();
			(*real_out)<<NFO_HEADER(NFOversion);
			if (NFOversion > 6) {
					// (re)insert default escapes
					for (const esc &e : escapes) {
						InsertEscape(e.str + 1, e.byte);
					}
					(*real_out)<<"// Escapes:";
					int oldbyte = -1;

					for (int act = 0; act < 255; act++) {
						for (const auto &p : nfo_escapes) {
							if (p.first[0] != act) continue;

							if (p.second == oldbyte) {
								(*real_out)<<" =";
								--oldbyte;
							} else if (p.second < oldbyte) {
								(*real_out)<<"\n// Escapes:";
								oldbyte = -1;
							}
							while (++oldbyte != p.second) {
								(*real_out)<<" "<<nfo_escapes[0].first;
							}
							(*real_out)<<" "<<p.first;
						}
					}
					(*real_out)<<"\n";

				for (const std::string &extra_line : extra_lines) {
					*real_out << extra_line << "\n";
				}
			}
			(*real_out)<<NFO_FORMAT(NFOversion);
			if(isPatch)(*real_out)<<"    0 * 4\t "<<mysprintf("%8x\n",GetState(DIFF)?0:_spritenum);
			(*real_out)<<outbuffer.str();
			pNfo=real_out;
			final_sanity();
			return 0;
		}
		inj_getline(in,sprite);
	}
}

/**
 * Extract a std::string token from the beginning of a std::string.
 * This can involve parsing a RPN expression.
 * @param[in,out] input         Input to extract integer from. The extracted data is removed from this std::string.
 * @param[out]    token         Extracted token.
 * @param[in,out] processed     Processed data. The extracte data is appended to this std::string.
 * @param[in,out] anyprocessing Is set to true, if the data added to \a processed differs from the date removed
 *                              from \a input. E.g. because of parsing an RPN expression.
 * @return true on error
 */
static bool extract_string(std::string&input,std::string&token,std::string&processed,bool&)
{
	const char *start = input.c_str();
	const char *pos = start;
	while (isspace(*pos)) pos++;

	if (is_comment(input, pos - start)) {
		processed.append(input);
		input.erase();
		return true;
	}

	const char *end = pos;
	while (*end != '\0' && !isspace(*end)) end++;
	if (end == pos) return true;
	token = input.substr(pos - start, end - pos);
	while (isspace(*end)) end++;
	size_t count = end - start;
	processed.append(input, 0, count);
	input.erase(0, count);
	return false;
}

/**
 * Extract a decimal integer from the beginning of a std::string.
 * This can involve parsing a RPN expression.
 * @param[in,out] input         Input to extract integer from. The extracted data is removed from this std::string.
 * @param[out]    token         Extracted integer
 * @param[in,out] processed     Processed data. The extracte data is appended to this std::string.
 * @param[in,out] anyprocessing Is set to true, if the data added to \a processed differs from the date removed
 *                              from \a input. E.g. because of parsing an RPN expression.
 * @return true on error
 */
static bool extract_int(std::string&input,int&token,std::string&processed,bool&anyprocessing)
{
	const char *start = input.c_str();
	const char *pos = start;
	while (isspace(*pos)) pos++;
	const char *end = nullptr;
	token = strtol(pos, const_cast<char**>(&end), 10);
	if (pos == end) {
		if(RPNOFF()||*pos!='(') return true;
		size_t offs = pos - start;
		token = DoCalc(input,offs);
		if(offs==NPOS) return true;
		anyprocessing = true;
		input.erase(0, offs);
		processed.append(mysprintf(" %d", token));
	} else {
		size_t count = end - start;
		processed.append(input, 0, count);
		input.erase(0, count);
	}
	return false;
}

/**
 * Extract a hexadecimal integer from the beginning of a std::string.
 * This can involve parsing a RPN expression.
 * @param[in,out] input         Input to extract integer from. The extracted data is removed from this std::string.
 * @param[out]    token         Extracted integer
 * @param[in,out] processed     Processed data. The extracte data is appended to this std::string.
 * @param[in,out] anyprocessing Is set to true, if the data added to \a processed differs from the date removed
 *                              from \a input. E.g. because of parsing an RPN expression.
 * @return true on error
 */
static bool extract_hex(std::string&input,int&token,std::string&processed,bool&)
{
	const char *start = input.c_str();
	const char *pos = start;
	while (isspace(*pos)) pos++;
	const char *end = nullptr;
	token = strtol(pos, const_cast<char**>(&end), 16);
	if (pos == end) return true;
	size_t count = end - start;
	processed.append(input, 0, count);
	input.erase(0, count);
	return false;
}

bool verify_real(std::string&data,RealSpriteState&formats){
	std::string::size_type loc=NPOS;
	std::string udata=UCase(data);
	while(true){
		loc=udata.find(".PCX",loc+1);
		if(loc==NPOS)
			loc = udata.find(".PNG",loc+1);
		if(loc==NPOS){
			IssueMessage(0,REAL_NO_FILENAME);
			return false;
		}
		if(isspace(data[loc+4]))break;
	}
	std::string name=data.substr(0,loc+4);

	if(NFOversion>=32){
		std::string depth;
		int xpos, ypos, xsize, ysize, xrel, yrel, zoom;
		std::string meta=data.substr(loc+5);
		std::string processed;
		bool anyprocessing = false;
		if (extract_string(meta,depth,processed,anyprocessing)) { IssueMessage(0,REAL_MISSING_DATA,"depth");  return COMMENTOFF(); }
		if (depth=="mask"){
			if (!formats.mask_allowed) {
				IssueMessage(0,REAL_32BPP_BEFORE_MASK);  return COMMENTOFF();
			}
			formats.mask_allowed = false;
			if (extract_int(meta,xpos, processed,anyprocessing)) { IssueMessage(0,REAL_MISSING_DATA,"xpos");  return COMMENTOFF(); }
			if (extract_int(meta,ypos, processed,anyprocessing)) { IssueMessage(0,REAL_MISSING_DATA,"ypos");  return COMMENTOFF(); }

			if(xpos<0)IssueMessage(ERROR,REAL_VAL_TOO_SMALL,XPOS,0);
			if(ypos<0)IssueMessage(ERROR,REAL_VAL_TOO_SMALL,YPOS,0);

			std::string flag;
			while (!extract_string(meta,flag,processed,anyprocessing)) {
				{ IssueMessage(0,REAL_UNKNOWN_FLAG,flag.c_str()); return COMMENTOFF(); }
			}
		} else if (depth=="32bpp"||depth=="8bpp"){
			formats.mask_allowed = depth=="32bpp";

			std::string zoom_str;
			if (extract_int(meta,xpos, processed,anyprocessing)) { IssueMessage(0,REAL_MISSING_DATA,"xpos");  return COMMENTOFF(); }
			if (extract_int(meta,ypos, processed,anyprocessing)) { IssueMessage(0,REAL_MISSING_DATA,"ypos");  return COMMENTOFF(); }
			if (extract_int(meta,xsize,processed,anyprocessing)) { IssueMessage(0,REAL_MISSING_DATA,"xsize"); return COMMENTOFF(); }
			if (extract_int(meta,ysize,processed,anyprocessing)) { IssueMessage(0,REAL_MISSING_DATA,"ysize"); return COMMENTOFF(); }
			if (extract_int(meta,xrel, processed,anyprocessing)) { IssueMessage(0,REAL_MISSING_DATA,"xrel");  return COMMENTOFF(); }
			if (extract_int(meta,yrel, processed,anyprocessing)) { IssueMessage(0,REAL_MISSING_DATA,"yrel");  return COMMENTOFF(); }
			if (extract_string(meta,zoom_str,processed,anyprocessing)) { IssueMessage(0,REAL_MISSING_DATA,"zoom");  return COMMENTOFF(); }

			if(xpos<0)IssueMessage(ERROR,REAL_VAL_TOO_SMALL,XPOS,0);
			if(ypos<0)IssueMessage(ERROR,REAL_VAL_TOO_SMALL,YPOS,0);
			if(xsize<1)IssueMessage(ERROR,REAL_VAL_TOO_SMALL,XSIZE,1);
			else if(xsize>0xFFFF)IssueMessage(ERROR,REAL_VAL_TOO_LARGE,XSIZE,0xFFFF);
			if(ysize<1)IssueMessage(ERROR,REAL_VAL_TOO_SMALL,YSIZE,1);
			else if(ysize>0xFFFF)IssueMessage(ERROR,REAL_VAL_TOO_LARGE,YSIZE,0xFFFF);
			if(xsize*ysize>0xFFFFFF)IssueMessage(ERROR,REAL_SPRITE_TOO_LARGE); // arbitrary but sane limit
			if(xrel<-32768)IssueMessage(ERROR,REAL_VAL_TOO_SMALL,XREL,-32768);
			else if(xrel>32767)IssueMessage(ERROR,REAL_VAL_TOO_LARGE,XREL,32767);
			if(yrel<-32768)IssueMessage(ERROR,REAL_VAL_TOO_SMALL,YREL,-32768);
			else if(yrel>32767)IssueMessage(ERROR,REAL_VAL_TOO_LARGE,YREL,32767);

			if (zoom_str=="normal") zoom = 0;
			else if (zoom_str=="zi4") zoom = 1;
			else if (zoom_str=="zi2") zoom = 2;
			else if (zoom_str=="zo2") zoom = 3;
			else if (zoom_str=="zo4") zoom = 4;
			else if (zoom_str=="zo8") zoom = 5;
			else { IssueMessage(0,REAL_MISSING_DATA,"zoom"); return COMMENTOFF(); }

			std::string flag;
			bool chunked = false, nocrop = false, rtl = false;
			while (!extract_string(meta,flag,processed,anyprocessing)) {
				if (!chunked&&flag=="chunked") chunked = true;
				else if (!nocrop&&flag=="nocrop") nocrop = true;
				else if (!rtl&&flag=="rtl") rtl = true;
				else { IssueMessage(0,REAL_UNKNOWN_FLAG,flag.c_str()); return COMMENTOFF(); }
			}

			RealSpriteFormat format;
			format.rtl = rtl;
			format.bpp32 = depth=="32bpp";
			format.zoom = zoom;

			if (formats.present.count(format) > 0) { IssueMessage(0,REAL_DUPLICATE_ZOOM); return COMMENTOFF(); }
			formats.present.insert(format);
		} else {
			IssueMessage(0,REAL_MISSING_DATA,"depth");
			return COMMENTOFF();
		}
		if (anyprocessing) data=data.substr(0,loc+5)+processed+meta;
		return true;
	}else{
		int xpos, ypos, comp, ysize, xsize, xrel, yrel;
		std::string meta=data.substr(loc+5);
		std::string processed;
		bool anyprocessing = false;

		if (extract_int(meta,xpos, processed,anyprocessing)) { IssueMessage(0,REAL_MISSING_DATA,"xpos");  return COMMENTOFF(); }
		if (extract_int(meta,ypos, processed,anyprocessing)) { IssueMessage(0,REAL_MISSING_DATA,"ypos");  return COMMENTOFF(); }
		if (extract_hex(meta,comp, processed,anyprocessing)) { IssueMessage(0,REAL_MISSING_DATA,"comp");  return COMMENTOFF(); }
		if (extract_int(meta,ysize,processed,anyprocessing)) { IssueMessage(0,REAL_MISSING_DATA,"ysize"); return COMMENTOFF(); }
		if (extract_int(meta,xsize,processed,anyprocessing)) { IssueMessage(0,REAL_MISSING_DATA,"xsize"); return COMMENTOFF(); }
		if (extract_int(meta,xrel, processed,anyprocessing)) { IssueMessage(0,REAL_MISSING_DATA,"xrel");  return COMMENTOFF(); }
		if (extract_int(meta,yrel, processed,anyprocessing)) { IssueMessage(0,REAL_MISSING_DATA,"yrel");  return COMMENTOFF(); }

		if (anyprocessing) data=data.substr(0,loc+5)+processed+meta;

		if(xpos<0)IssueMessage(ERROR,REAL_VAL_TOO_SMALL,XPOS,0);
		if(ypos<0)IssueMessage(ERROR,REAL_VAL_TOO_SMALL,YPOS,0);
		if(!(comp&1)||(comp&0x4B)!=comp)IssueMessage(comp==0xFF?ERROR:WARNING1,REAL_BAD_COMP,comp);
		if(xsize<1)IssueMessage(ERROR,REAL_VAL_TOO_SMALL,XSIZE,1);
		else if(xsize>0xFFFF)IssueMessage(ERROR,REAL_VAL_TOO_LARGE,XSIZE,0xFFFF);
		if(ysize<1)IssueMessage(ERROR,REAL_VAL_TOO_SMALL,YSIZE,1);
		else if(ysize>0xFF)IssueMessage(ERROR,REAL_VAL_TOO_LARGE,YSIZE,0xFF);
		if(xsize*ysize>0xFFFF)IssueMessage(ERROR,REAL_SPRITE_TOO_LARGE);
		if(xrel<-32768)IssueMessage(ERROR,REAL_VAL_TOO_SMALL,XREL,-32768);
		else if(xrel>32767)IssueMessage(ERROR,REAL_VAL_TOO_LARGE,XREL,32767);
		if(yrel<-32768)IssueMessage(ERROR,REAL_VAL_TOO_SMALL,YREL,-32768);
		else if(yrel>32767)IssueMessage(ERROR,REAL_VAL_TOO_LARGE,YREL,32767);
		return true;
	}
}

void output_buffer(const std::string&sprite,bool isPatch,int spriteno){
	PseudoSprite data(sprite,spriteno);
	if(data.IsValid()){
		_spritenum++;
		if(isPatch)check_sprite(data);
		else{
			data.SetAllHex();
			data.SetEol(32,1);
			data.SetEol(64,1);
			data.SetEol(96,1);
			data.SetEol(128,1);
			data.SetEol(160,1);
			data.SetEol(192,1);
			data.SetEol(224,1);
		}
	}
	(*pNfo)<<data;
}
