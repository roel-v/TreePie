#include <windows.h>
#include "finderWrap.h"

finderWrap::finderWrap(void)
{
}

finderWrap::~finderWrap(void)
{
}

HANDLE
finderWrap::FirstFile(
    __in  LPCSTR lpFileName,
    __out LPWIN32_FIND_DATA lpFindFileData
		){
			return FindFirstFile(lpFileName,lpFindFileData);
}

BOOL
finderWrap::NextFile(
    __in  HANDLE hFindFile,
    __out LPWIN32_FIND_DATA lpFindFileData
		){
			return FindNextFile(hFindFile,lpFindFileData);
		
}

