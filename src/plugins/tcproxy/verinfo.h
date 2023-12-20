#pragma once

struct VERINFO {
	TCHAR szName[64];
	TCHAR szVersion[16];
	TCHAR szCopyright[64];
	TCHAR szDescription[128];
};

bool GetVerInfo(LPCTSTR pszFileName, VERINFO &verinfo);
bool GetVerInfo(VERINFO &verinfo);


HRESULT GetCommCtrlVersion(LPDWORD pdwMajor, LPDWORD pdwMinor);
