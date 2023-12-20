#include "precomp.h"
#include "verinfo.h"
#include "globals.h"


#pragma pack(push, 1)
typedef struct {
	WORD wLanguage;
	WORD wCodePage;
} LANGANDCODEPAGE, *PLANGANDCODEPAGE;
#pragma pack(pop)


bool GetVerInfo(LPCTSTR pszFileName, VERINFO &verinfo)
{
	DWORD dwInfoSize;
	DWORD dwHandle;
	void *pData;
	bool res = false;

	memset(&verinfo, 0, sizeof(VERINFO));

	dwInfoSize = GetFileVersionInfoSize(pszFileName, &dwHandle);
	if (!dwInfoSize)
		return false;

	pData = malloc(dwInfoSize);
	if (!pData)
		return false;
	
	if (GetFileVersionInfo(pszFileName, dwHandle, dwInfoSize, pData)) {
		PLANGANDCODEPAGE trans;
		UINT len;
		UINT i;
		LANGID deflang;
		LANGANDCODEPAGE lang = {0, 0};
		TCHAR str[256];	
		LPCTSTR pstr;

		if (VerQueryValue(pData, _T("\\VarFileInfo\\Translation"),
			(LPVOID*)&trans, &len))
		{
			// if there is just single available translation choose it...
			if (len / sizeof(LANGANDCODEPAGE) == 1) {
				lang = *trans;
				goto havelang;
			}
			
			// ... if there are multiple translations, look for exact
			// default language...

			// see:
			//	HOWTO: Determine Default Language ID of Windows 95 or WinNT (181604)
			//	GetSystemDefaultUILanguage (Win Me/2K+)
			deflang = GetSystemDefaultLangID();
			for (i = 0; i < len / sizeof(LANGANDCODEPAGE); i++) {
				if (trans[i].wLanguage == deflang) {
					lang = trans[i];
					goto havelang;
				}
			}

			// ...else look for primary language...
			deflang = PRIMARYLANGID(deflang);
			for (i = 0; i < len / sizeof(LANGANDCODEPAGE); i++) {
				if (PRIMARYLANGID(trans[i].wLanguage) == deflang) {
					lang = trans[i];
					goto havelang;
				}
			}

			// ... if not found, try to select english...
			deflang = MAKELANGID(LANG_ENGLISH, SUBLANG_NEUTRAL);
			for (i = 0; i < len / sizeof(LANGANDCODEPAGE); i++) {
				if (PRIMARYLANGID(trans[i].wLanguage) == deflang) {
					lang = trans[i];
					goto havelang;
				}
			}

			// ... if everything fails select first record
			lang = *trans;
havelang:
			
			// name
			wnsprintf(str, COUNTOF(str),
				_T("\\StringFileInfo\\%04X%04X\\ProductName"),
				lang.wLanguage, lang.wCodePage);
			if (VerQueryValue(pData, str, (LPVOID*)&pstr, &len)) {
				StringCchCopy(verinfo.szName, COUNTOF(verinfo.szName), pstr);
			}

			// version
			wnsprintf(str, COUNTOF(str),
				_T("\\StringFileInfo\\%04X%04X\\ProductVersion"),
				lang.wLanguage, lang.wCodePage);
			if (VerQueryValue(pData, str, (LPVOID*)&pstr, &len)) {
				StringCchCopy(verinfo.szVersion, COUNTOF(verinfo.szVersion), pstr);
			}

			// description
			wnsprintf(str, COUNTOF(str),
				_T("\\StringFileInfo\\%04X%04X\\FileDescription"),
				lang.wLanguage, lang.wCodePage);
			if (VerQueryValue(pData, str, (LPVOID*)&pstr, &len)) {
				StringCchCopy(verinfo.szDescription, COUNTOF(verinfo.szDescription), pstr);
			}

			// copyright
			wnsprintf(str, COUNTOF(str),
				_T("\\StringFileInfo\\%04X%04X\\LegalCopyright"),
				lang.wLanguage, lang.wCodePage);
			if (VerQueryValue(pData, str, (LPVOID*)&pstr, &len)) {
				StringCchCopy(verinfo.szCopyright, COUNTOF(verinfo.szCopyright), pstr);
			}

			res = true;
		}
	}

	free(pData);
	return res;
}


bool GetVerInfo(VERINFO &verinfo)
{
	TCHAR szModuleName[MAX_PATH];
	
	if (!GetModuleFileName(g_hInstance, szModuleName, COUNTOF(szModuleName)))
		return false;
		
	return GetVerInfo(szModuleName, verinfo);	
}


////////////////////////////////////////////////////////////////////////////////
// stolen from ATL

HRESULT GetDllVersion(HINSTANCE hInstDLL, DLLVERSIONINFO* pDllVersionInfo)
{
	// We must get this function explicitly because some DLLs don't implement it.
	DLLGETVERSIONPROC pfnDllGetVersion = (DLLGETVERSIONPROC)::GetProcAddress(hInstDLL, "DllGetVersion");
	if(pfnDllGetVersion == NULL)
		return E_NOTIMPL;

	return (*pfnDllGetVersion)(pDllVersionInfo);
}

HRESULT GetDllVersion(LPCTSTR lpstrDllName, DLLVERSIONINFO* pDllVersionInfo)
{
	HINSTANCE hInstDLL = ::LoadLibrary(lpstrDllName);
	if(hInstDLL == NULL)
		return HRESULT_FROM_WIN32(GetLastError());
	HRESULT hRet = GetDllVersion(hInstDLL, pDllVersionInfo);
	::FreeLibrary(hInstDLL);
	return hRet;
}

// Common Control Versions:
//   Win95/WinNT 4.0    maj=4 min=00
//   IE 3.x             maj=4 min=70
//   IE 4.0             maj=4 min=71
//   IE 5.0             maj=5 min=80
//   Win2000            maj=5 min=81
HRESULT GetCommCtrlVersion(LPDWORD pdwMajor, LPDWORD pdwMinor)
{
	DLLVERSIONINFO dvi;
	memset(&dvi, 0, sizeof(dvi));
	dvi.cbSize = sizeof(dvi);

	HRESULT hRet = GetDllVersion(_T("comctl32.dll"), &dvi);

	if(SUCCEEDED(hRet))
	{
		*pdwMajor = dvi.dwMajorVersion;
		*pdwMinor = dvi.dwMinorVersion;
	}
	else if(hRet == E_NOTIMPL)
	{
		// If DllGetVersion is not there, then the DLL is a version
		// previous to the one shipped with IE 3.x
		*pdwMajor = 4;
		*pdwMinor = 0;
		hRet = S_OK;
	}

	return hRet;
}
