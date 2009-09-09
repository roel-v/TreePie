#pragma once
class finderWrap
{
public:
	finderWrap(void);
	~finderWrap(void);
	WINBASEAPI
	__out
	HANDLE
	WINAPI
	FirstFile(
    __in  LPCSTR lpFileName,
    __out LPWIN32_FIND_DATA lpFindFileData
			);

	WINBASEAPI
	BOOL
	WINAPI
	NextFile(
			__in  HANDLE hFindFile,
			__out LPWIN32_FIND_DATA lpFindFileData
			);


};
