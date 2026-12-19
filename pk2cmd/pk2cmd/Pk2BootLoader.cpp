//                            Software License Agreement
//
// Copyright (c) 2005-2009, Microchip Technology Inc. All rights reserved.
//
// You may use, copy, modify and distribute the Software for use with Microchip
// products only.  If you distribute the Software or its derivatives, the
// Software must have this entire copyright and disclaimer notice prominently
// posted in a location where end users will see it (e.g., installation program,
// program headers, About Box, etc.).  To the maximum extent permitted by law,
// this Software is distributed "AS IS" and WITHOUT ANY WARRANTY INCLUDING BUT
// NOT LIMITED TO ANY IMPLIED WARRANTY OF MERCHANTABILITY, FITNESS FOR
// PARTICULAR PURPOSE, or NON-INFRINGEMENT. IN NO EVENT WILL MICROCHIP OR ITS
// LICENSORS BE LIABLE FOR ANY INCIDENTAL, SPECIAL, INDIRECT OR CONSEQUENTIAL
// DAMAGES OF ANY KIND ARISING FROM OR RELATED TO THE USE, MODIFICATION OR
// DISTRIBUTION OF THIS SOFTWARE OR ITS DERIVATIVES.
//
//---------------------------------------------------------------------------
#include "stdafx.h"
#include "Pk2BootLoader.h"
#ifdef WIN32
#include "Windows.h"
#endif

Pk2BootLoader::Pk2BootLoader(void)
{
}

Pk2BootLoader::~Pk2BootLoader(void)
{
}

bool Pk2BootLoader::ReadHexAndDownload(_TCHAR* fileName, CPICkitFunctions* picFuncs, int unitIndex)
{
	FILE *hexfile;
	errno_t err;
	_TCHAR fileLine[MAX_BLLINE_LEN] ="";
	unsigned char flashWriteData[3+32];  // 3 address bytes plus 32 data bytes.
	int i;

    if ((err = _tfopen_s(&hexfile, fileName, "rt")) == 0)
	{          
		printf("Downloading OS...\n");
        if (!feof(hexfile))
        {
            picFuncs->EnterBootloader();
			picFuncs->ClosePICkit2Device(); //needed for Macs
            Sleep(3000);                 
            for (i = 0; i < 10; i++)
            {
                if (picFuncs->DetectPICkit2Device(unitIndex, true) && picFuncs->VerifyBootloaderMode())
                {
                    break;
                }
				printf("no pk2\n");
                Sleep(500);                                   
            }
            if (i == 10)
            {
            	if (hexfile != NULL)
					fclose(hexfile);
                return false;
            }
        }
        // erase PICkit 2 firmware flash
        picFuncs->BL_EraseFlash();
        
        bool second16 = false;

        while (!feof(hexfile))
        {
			if(_fgetts(fileLine, MAX_BLLINE_LEN, hexfile) == NULL)
		   {
			   printf("\n Error reading OS hex file.\n");
		   		if (hexfile != NULL)
					fclose(hexfile);
				return false;
		   }
            if ((fileLine[0] == ':') && (_tcslen(fileLine) >= 11))
            { // skip line if not hex line entry,or not minimum length ":BBAAAATTCC"
				int byteCount = ParseHex(&fileLine[1], 2);
				int fileAddress = ParseHex(&fileLine[3], 4);
				int recordType = ParseHex(&fileLine[7], 2);

                if ((second16) && ((fileAddress & 0x00000010) == 0))
                {// if just moved to new 32-byte boundary.
                    picFuncs->BL_WriteFlash(flashWriteData);
                    for (int x = 0; x < 35; x++)
                    { // clear array for skipped bytes in hex file
                        flashWriteData[x] = 0xFF;
                    }
                }
                
                second16 = ((fileAddress & 0x00000010) == 0x10);
                
                if (recordType == 0)
                { // Data Record}
                    if ((fileAddress >= 0x2000) && (fileAddress < 0x7FE0))
                    { // don't program 5555 key at last address until after verification.
                        if (!second16)
                        {
                            int rowAddress = fileAddress & 0xFFE0;
                            flashWriteData[0] = (unsigned char)(rowAddress & 0xFF);
                            flashWriteData[1] = (unsigned char)((rowAddress >> 8) & 0xFF);
                            flashWriteData[2] = 0x00;  // address upper
                        }
                    
                        if ((int)_tcslen(fileLine) >= (11 + (2 * byteCount)))
                        { // skip if line isn't long enough for bytecount.                    
                            int startByte = fileAddress & 0x000F;
                            int endByte = startByte + byteCount;

                            int offset = 3;
                            if (second16)
                            {
                                offset = 19;
                            }
                            for (int rowByte = 0; rowByte < 16; rowByte++)
                            {
                                if ((rowByte >= startByte) && (rowByte < endByte))
                                {
                                    // get the byte value from hex file
									unsigned int wordByte = ParseHex(&fileLine[9 + (2 * (rowByte - startByte))], 2);
                                    flashWriteData[offset + rowByte] = (unsigned char)(wordByte & 0xFF);
                                }

                            }

                        }
                    }
                    
                } // end if (recordType == 0)  

                if (recordType == 1)
                { // end of record
                    break;
                }
            }              
		}
        picFuncs->BL_WriteFlash(flashWriteData); // write last row
    	if (hexfile != NULL)
		{
			fclose(hexfile);
		}
        return true;
	}
	else
    {
        if (hexfile != NULL)
			fclose(hexfile);
        return false;
    }
}   

bool Pk2BootLoader::ReadHexAndVerify(_TCHAR* fileName, CPICkitFunctions* picFuncs)
{

	FILE *hexfile;
	errno_t err;
	bool verified = true;       
    int lastAddress = 0;  
	_TCHAR fileLine[MAX_BLLINE_LEN] ="";

    if ((err = _tfopen_s(&hexfile, fileName, "rt")) == 0)
	{          
		printf("Verifying new OS...\n");
        while (!feof(hexfile))
        {
		   if (_fgetts(fileLine, MAX_BLLINE_LEN, hexfile) == NULL)
		   {
			   printf("\n Error reading OS hex file.\n");
		   		if (hexfile != NULL)
					fclose(hexfile);
				return false;
		   }
			if ((fileLine[0] == ':') && (_tcslen(fileLine) >= 11))
            { // skip line if not hex line entry,or not minimum length ":BBAAAATTCC"
				int byteCount = ParseHex(&fileLine[1], 2);
				int fileAddress = ParseHex(&fileLine[3], 4);
				int recordType = ParseHex(&fileLine[7], 2);

                if (recordType == 0)
                { // Data Record}
                    if ((fileAddress >= 0x2000) && (fileAddress < 0x7FE0))
                    { // don't check bootloader stuff.
                        int startByte = fileAddress & 0x000F; // read 16 bytes at a time.
                        int firstAddress = fileAddress & 0xFFF0;
                        if (lastAddress != firstAddress)
                        { // only read if next line in different 16-byte block
                            picFuncs->BL_ReadFlash16(firstAddress);
                        }
                        if ((int)_tcslen(fileLine) >= (11 + (2 * byteCount)))
                        { // skip if line isn't long enough for bytecount.                    
                            for (int lineByte = 0; lineByte < byteCount; lineByte++)
                            {
                                // get the byte value from hex file
                                unsigned int wordByte = ParseHex(&fileLine[9 + (2 * lineByte)], 2);
                                if (picFuncs->Usb_read_array[5 + startByte + lineByte] != (unsigned char)(wordByte & 0xFF))
                                {
                                    verified  = false;
                                    recordType = 1;
                                    break;   
                                }
                            }
                        }
                        lastAddress = firstAddress;
                    }
                } // end if (recordType == 0)  



                if (recordType == 1)
                { // end of record
                    break;
                }
            }            

        }
        if (hexfile != NULL)
			fclose(hexfile);
        return verified;
    }
	else
    {
        return false;
    }                

}

// PICkit 3 firmware layout, as hex file byte addresses. (2 per PIC24 address unit)
#define PK3_OS_START	0x01000
#define PK3_BL_START	0x1E000
#define PK3_FLASH_END	0x56000		// PIC24FJ256GB106
#define PK3_ROW_BYTES	192			// 64 instructions, 3 bytes each
#define PK3_BL_FILE		"PK3BLV011405.hex"

// Find a file as given, or else next to the OS file or in the install directory
bool Pk2BootLoader::OpenPK3File(const std::string& fileName, const std::string& osFileName, std::string& path)
{
	std::string dir;
	size_t slash = osFileName.find_last_of("/\\");

	if (slash != std::string::npos)
		dir = osFileName.substr(0, slash + 1);

	const std::string candidates[] = {fileName, dir + fileName, dir + "../release/" + fileName,
		"/usr/share/pk2/" + fileName};

	for (int i = 0; i < 4; i++)
	{
		FILE *f = fopen(candidates[i].c_str(), "rb");
		if (f != NULL)
		{
			fclose(f);
			path = candidates[i];
			return true;
		}
	}
	return false;
}

// Read a firmware hex file, which must start at 'start' and stay below 'end'
bool Pk2BootLoader::ReadPK3Hex(const std::string& path, unsigned int start, unsigned int end, PK3Image& image)
{
	char line[600];
	std::vector<unsigned char> flash(end - start, 0xFF);
	unsigned int segment = 0, first = end, last = 0;
	bool ok = true, eof = false;
	FILE *f = fopen(path.c_str(), "rb");

	if (f == NULL)
		return false;

	while (ok && !eof && (fgets(line, sizeof(line), f) != NULL))
	{
		if (line[0] != ':')
			continue;

		int length = (int)strcspn(line, "\r\n");
		int count = (length >= 11) ? ParseHex(&line[1], 2) : 0;

		if ((length != 11 + 2 * count) || ((int)strspn(&line[1], "0123456789ABCDEFabcdef") != length - 1))
		{
			ok = false;
			break;
		}

		unsigned char sum = 0;
		for (int i = 1; i < length; i += 2)
			sum += (unsigned char)ParseHex(&line[i], 2);

		int type = ParseHex(&line[7], 2);
		if ((sum != 0) || (((type == 2) || (type == 4)) && (count != 2)))
			ok = false;
		else if (type == 0)
		{
			unsigned int address = segment + ParseHex(&line[3], 4);
			if ((address < start) || (address + count > end))
				ok = false;
			else if (count > 0)
			{
				for (int i = 0; i < count; i++)
					flash[address - start + i] = (unsigned char)ParseHex(&line[9 + 2 * i], 2);
				if (address < first)
					first = address;
				if (address + count > last)
					last = address + count;
			}
		}
		else if (type == 1)
			eof = true;
		else if (type == 2)
			segment = (unsigned int)ParseHex(&line[9], 4) << 4;
		else if (type == 4)
			segment = (unsigned int)ParseHex(&line[9], 4) << 16;
	}
	fclose(f);

	if (!ok || !eof || (first != start))
	{
		printf("%s is not a valid PICkit 3 firmware file for this operation.\n", path.c_str());
		return false;
	}

	// Drop the phantom byte of each instruction, and fill up the last row
	image.wordAddress = start / 2;
	image.data.clear();
	for (unsigned int i = 0; i < last - start; i += 4)
		for (unsigned int j = 0; j < 3; j++)
			image.data.push_back(flash[i + j]);
	while (image.data.size() % PK3_ROW_BYTES)
		image.data.push_back(0);

	return true;
}

// Wait for the unit to restart in the given mode
bool Pk2BootLoader::WaitForPK3(CPICkitFunctions* picFuncs, int unitIndex, int mode)
{
	picFuncs->ClosePICkit2Device();
	Sleep(2000);

	for (int i = 0; i < 40; i++)
	{
		if (picFuncs->DetectPICkit2Device(unitIndex, true) && (picFuncs->type() == Pickit3)
			&& (picFuncs->PK3_Mode == mode) && !picFuncs->PK3_OutOfSync)
			return true;

		picFuncs->ClosePICkit2Device();
		Sleep(500);
	}
	return false;
}

bool Pk2BootLoader::DownloadPK3(_TCHAR* fileName, CPICkitFunctions* picFuncs, int unitIndex)
{
#ifdef WIN32
	// The Windows USB read can't report a timeout, which makes this unsafe.
	printf("Use the PICkit 3 Programmer application to update the PICkit 3 OS on Windows.\n");
	return false;
#else
	std::string osPath, blPath;
	PK3Image os, bl;

	// Check everything before touching the unit
	if (!OpenPK3File(fileName, fileName, osPath))
	{
		printf("Error opening hex file %s\n", fileName);
		return false;
	}
	if (!ReadPK3Hex(osPath, PK3_OS_START, PK3_BL_START, os))
		return false;

	if (picFuncs->PK3_OutOfSync)
	{
		printf("PICkit 3 communication is out of sync, nothing was written.\n");
		printf("Unplug the PICkit 3, plug it back in, and try again.\n");
		return false;
	}

	if (picFuncs->PK3_Mode == CPICkitFunctions::PK3_MODE_MPLAB)
	{
		// MPLAB firmware can't load the scripting OS directly, only a bootloader
		if (!OpenPK3File(PK3_BL_FILE, fileName, blPath))
		{
			printf("%s is needed to replace the MPLAB firmware.\n", PK3_BL_FILE);
			printf("Copy it to the same directory with the OS file.\n");
			return false;
		}
		if (!ReadPK3Hex(blPath, PK3_BL_START, PK3_FLASH_END, bl))
			return false;

		printf("Downloading PICkit 3 bootloader (%s)...\n", blPath.c_str());
		fflush(stdout);
		if (!picFuncs->PK3_WriteImage(CPICkitFunctions::FWCMD_PK3_WRITE_BOOTLOADER, bl.wordAddress,
			&bl.data[0], (unsigned int)bl.data.size()))
			return false;
	}
	else if (picFuncs->PK3_Mode == CPICkitFunctions::PK3_MODE_SCRIPTING)
	{
		if (!picFuncs->PK3_TestBootloader() || !picFuncs->PK3_SwitchToBootloader())
		{
			printf("No bootloader found on PICkit 3.\n");
			return false;
		}
	}
	else if (picFuncs->PK3_Mode != CPICkitFunctions::PK3_MODE_BOOTLOADER)
	{
		printf("PICkit 3 firmware not recognized.\n");
		return false;
	}

	if (picFuncs->PK3_Mode != CPICkitFunctions::PK3_MODE_BOOTLOADER)
	{
		printf("Waiting for PICkit 3 bootloader...\n");
		fflush(stdout);
		if (!WaitForPK3(picFuncs, unitIndex, CPICkitFunctions::PK3_MODE_BOOTLOADER))
		{
			printf("PICkit 3 did not restart in bootloader mode.\n");
			return false;
		}
	}

	printf("Downloading PICkit 3 OS (%s)...\n", osPath.c_str());
	fflush(stdout);
	if (!picFuncs->PK3_WriteImage(CPICkitFunctions::FWCMD_PK3_WRITE_OS, os.wordAddress,
		&os.data[0], (unsigned int)os.data.size()))
		return false;

	printf("Waiting for PICkit 3 to restart...\n");
	fflush(stdout);
	if (!WaitForPK3(picFuncs, unitIndex, CPICkitFunctions::PK3_MODE_SCRIPTING))
	{
		printf("PICkit 3 did not restart with the new OS.\n");
		return false;
	}
	return true;
#endif
}

int Pk2BootLoader::ParseHex(_TCHAR* characters, int length)
{
	int integer = 0;
	
	for (int i = 0; i < length; i++)
	{
		integer *= 16;
		switch(*(characters + i))
		{
			case '1':
				integer += 1;
				break;

			case '2':
				integer += 2;
				break;

			case '3':
				integer += 3;
				break;

			case '4':
				integer += 4;
				break;

			case '5':
				integer += 5;
				break;

			case '6':
				integer += 6;
				break;

			case '7':
				integer += 7;
				break;

			case '8':
				integer += 8;
				break;

			case '9':
				integer += 9;
				break;

			case 'A':
			case 'a':
				integer += 10;
				break;

			case 'B':
			case 'b':
				integer += 11;
				break;

			case 'C':
			case 'c':
				integer += 12;
				break;

			case 'D':
			case 'd':
				integer += 13;
				break;

			case 'E':
			case 'e':
				integer += 14;
				break;

			case 'F':
			case 'f':
				integer += 15;
				break;
		}
	}
	return integer;
}
