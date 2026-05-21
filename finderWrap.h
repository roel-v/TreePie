#pragma once
#include <windows.h>

class finderWrap
{
public:
	finderWrap(void);
	~finderWrap(void);
	__out
	HANDLE
	WINAPI
	FirstFile(
    __in  LPCSTR lpFileName,
    __out LPWIN32_FIND_DATA lpFindFileData
			);

	BOOL
	WINAPI
	NextFile(
			__in  HANDLE hFindFile,
			__out LPWIN32_FIND_DATA lpFindFileData
			);


};
