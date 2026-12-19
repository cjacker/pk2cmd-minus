#pragma once
#include "PICkitFunctions.h"
#include <string>
#include <vector>

#define MAX_BLLINE_LEN 80

class Pk2BootLoader
{
public:
	Pk2BootLoader(void);
	~Pk2BootLoader(void);
	bool ReadHexAndDownload(_TCHAR* fileName, CPICkitFunctions* picFuncs, int unitIndex);
	bool ReadHexAndVerify(_TCHAR* fileName, CPICkitFunctions* picFuncs);
	bool DownloadPK3(_TCHAR* fileName, CPICkitFunctions* picFuncs, int unitIndex);
	int ParseHex(_TCHAR* characters, int length);

private:
	struct PK3Image
	{
		unsigned int wordAddress;
		std::vector<unsigned char> data;
	};
	bool OpenPK3File(const std::string& fileName, const std::string& osFileName, std::string& path);
	bool ReadPK3Hex(const std::string& path, unsigned int start, unsigned int end, PK3Image& image);
	bool WaitForPK3(CPICkitFunctions* picFuncs, int unitIndex, int mode);
};
