#include "precomp.h"
#include "utils.h"
#include "lang\lang.rh"
#include "tcfs.h"
#include "tclist.h"
#include "tcpack.h"
#include "shim.h"
#include "globals.h"


void CreateSalFsName(
	LPTSTR pszOutputName,
	size_t cchOutputName,
	LPCTSTR pszInputName
)
{
	const TCHAR *pchSrc, *pchSrcMax;
	TCHAR *pchDst, *pchDstMax;
	
	pchSrc = pszInputName;
	pchSrcMax = pszInputName + _tcslen(pszInputName);
	pchDst = pszOutputName;
	pchDstMax = pszOutputName + cchOutputName - 1;

	while (pchSrc < pchSrcMax && pchDst < pchDstMax) {
		if (isalnum(*pchSrc) ||
			*pchSrc == TEXT('+') ||
			*pchSrc == TEXT('-') ||
			*pchSrc == TEXT('_'))
		{
			*pchDst = tolower(*pchSrc);
		}
		++pchDst;
		++pchSrc;
	}

	*pchDst = '\0';

	size_t len = pchDst - pszOutputName;

	if (len >= 4) {
		// remove the FS prefix/postfix
		if (strncmp(pszOutputName, TEXT("fs"), 2) == 0) {
			// prefix
			memmove(pszOutputName, pszOutputName + 2, len - 2);
			pszOutputName[len-2] = TEXT('\0');
		} else if (strncmp(pszOutputName + len - 2, TEXT("fs"), 2) == 0) {
			// postfix
			pszOutputName[len-2] = TEXT('\0');
		}
	} else if (len < 2) {
		StringCchCat(pszOutputName, cchOutputName, TEXT("fs"));
	}
}


HRESULT WinFindDataToSalFileData(CFileData &file, const WIN32_FIND_DATA &data)
{
	bool isUpDir;
		
	file.Name = SalamanderGeneral->DupStr(data.cFileName);
	if (file.Name == NULL)
		return HRESULT_FROM_WIN32(ERROR_OUTOFMEMORY);
	isUpDir = (strcmp(file.Name, "..") == 0);
	file.NameLen = (unsigned)strlen(file.Name);
	// trim
	//file.NameLen = MakeValidFileName(file.Name, file.NameLen);
	if (data.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) {
		// adresare nemaji pripony
		file.Ext = file.Name + file.NameLen;
	} else {
		char *s;
		s = strrchr(file.Name, '.');
		if (s > file.Name)
			file.Ext = s + 1;
		else
			file.Ext = file.Name + file.NameLen;
	}
	file.Size = CQuadWord(data.nFileSizeLow, data.nFileSizeHigh);
	file.Attr = data.dwFileAttributes;

	// it seems that TC only honors the D,R,A,H and S attributes
	// only plugin we have seen so far to report weird attributes
	// is NokiaFS
	if (g_oShimMgr.IsShimActive("nokiafs"))
	{
		file.Attr &=	FILE_ATTRIBUTE_DIRECTORY|
				FILE_ATTRIBUTE_READONLY	|
				FILE_ATTRIBUTE_ARCHIVE	|
				FILE_ATTRIBUTE_HIDDEN	|
				FILE_ATTRIBUTE_SYSTEM;
	}

	file.LastWrite = data.ftLastWriteTime;
	file.Hidden = file.Attr & FILE_ATTRIBUTE_HIDDEN ? 1 : 0;
	file.PluginData = NULL;
	file.DosName = NULL;
	if (file.Attr & FILE_ATTRIBUTE_REPARSE_POINT)
	{
		file.IsLink = 1;
	}
	else
	{
		if (file.Attr & FILE_ATTRIBUTE_DIRECTORY)
			file.IsLink = 0; // zjednodusime situaci (ignorujeme volume mount pointy a junction pointy)
		else
			file.IsLink = SalamanderGeneral->IsFileLink(file.Ext);
	}
	file.IsOffline = !isUpDir && (file.Attr & FILE_ATTRIBUTE_OFFLINE) ? 1 : 0;

	return S_OK;
}


void FreeSalFileData(CFileData &file)
{
	if (file.Name) {
		SalamanderGeneral->Free(file.Name);
		file.Name = NULL;
	}
	file.Ext = NULL;
	file.NameLen = 0;
	if (file.DosName) {
		SalamanderGeneral->Free(file.DosName);
		file.DosName = NULL;
	}
}


bool IsValidFiletime(const FILETIME *ft)
{
	if ((ft->dwLowDateTime == 0 && ft->dwHighDateTime == 0) ||
		(ft->dwLowDateTime > 0xFFFFFFF0 &&
		ft->dwHighDateTime == 0xFFFFFFFF))
	{
		return false;		
	}

	return true;
}


int RightTrimFileName(TCHAR *pszName, int len)
{	
	if (len < 0)
		len = (int)_tcslen(pszName);

	while (len > 0 && pszName[len-1] == TEXT(' ')) {
		pszName[len-1] = TEXT('\0');
		--len;
	}
	while (len > 0 && pszName[len-1] == TEXT('.')) {
		pszName[len-1] = TEXT('\0');
		--len;
	}
	while (len > 0 && pszName[len-1] == TEXT(' ')) {
		pszName[len-1] = TEXT('\0');
		--len;
	}

	return len;
}


void NotImplementedMsgBox(LPCTSTR pszFmt, ...)
{
	TCHAR szMessage[512];
	va_list ap;
	size_t cchRemaining;
	LPTSTR pszEnd;

	va_start(ap, pszFmt);

	StringCchCopyEx(szMessage, COUNTOF(szMessage),
		TEXT("Sorry, this function is not implemented yet.\r\n"),
		&pszEnd, &cchRemaining, 0);
	StringCchVPrintf(pszEnd, cchRemaining, pszFmt, ap);

	va_end(ap);

	SalamanderGeneral->SalMessageBox(
		SalamanderGeneral->GetMsgBoxParent(),
		szMessage,
		GetMsgBoxCaption(),
		MB_ICONINFORMATION | MB_OK);
}


INT_PTR DoMessageBox(
	HWND hWndParent,
	LPCTSTR pszText,
	LPCTSTR pszCaption,
	UINT uFlags
)
{
	if (GetWindowThreadProcessId(hWndParent, NULL) != GetCurrentThreadId())
	{
		hWndParent = NULL;
	}
	
	return SalamanderGeneral->SalMessageBox(
		hWndParent,
		pszText,
		pszCaption,
		uFlags);
}


HWND GetMsgBoxParentHWND()
{
	return SalamanderGeneral->GetMsgBoxParent();
}


BOOL PathIsExeA(const char *pszPath)
{
	static const char *aszExe[] = {
		".cmd", ".bat", ".pif", ".scf", ".exe", ".com", ".scr"
	};

	const char *pszExt = strrchr(pszPath, '.');
	if (!pszExt)
		return FALSE;

	for (int i = 0; i < COUNTOF(aszExe); i++)
	{
		if (_stricmp(pszExt, aszExe[i]) == 0)
			return TRUE;
	}

	return FALSE;
}


LPTSTR StrPrepend(LPTSTR pszEnd, LPTSTR pszMin, LPCTSTR pszAppend)
{
	size_t len;
	len = _tcslen(pszAppend);
	if (len == 0)
	{
		return pszEnd;
	}
	LPCTSTR p = pszAppend + len - 1;
	
	while (p >= pszAppend && pszEnd >= pszMin)
	{
		--pszEnd;
		*pszEnd = *p;		
		--p;
	}

	return pszEnd;
}


void DisplayPluginException(LPCTSTR pszPluginName)
{
	HWND hWndParent = GetMsgBoxParentHWND();
	TCHAR szMessageFmt[128];
	TCHAR szMessage[256];

	LoadString(GetLangInstance(), IDS_EXCEPTION, szMessageFmt, COUNTOF(szMessageFmt));
	StringCchPrintf(szMessage, COUNTOF(szMessage), szMessageFmt, pszPluginName);
	
	DoMessageBox(hWndParent, szMessage, GetMsgBoxCaption(), MB_ICONERROR);
}


void FormatFileData(
	__in const CFileData *pFile,
	__out_ecount(cchMax) PTSTR pszBuffer,
	__in size_t cchMax,
	__in UINT uValidFields
)
{
	size_t len;
	
	*pszBuffer = TEXT('\0');
	len = 0;

	if (uValidFields & VALID_DATA_SIZE)
	{
		SalamanderGeneral->NumberToStr(pszBuffer, pFile->Size);
		len = _tcslen(pszBuffer);
	}

	if (uValidFields & VALID_DATA_TIME)
	{
		SYSTEMTIME time;
		FILETIME localTime;
		TCHAR timestr[32];
		
		if (len > 0)
		{
			StringCchCat(pszBuffer, cchMax, TEXT(", "));
			len += 2;
		}

		FileTimeToLocalFileTime(&pFile->LastWrite, &localTime);
		FileTimeToSystemTime(&localTime, &time);

		len += GetDateFormat(LOCALE_USER_DEFAULT, DATE_SHORTDATE, &time, NULL, timestr, COUNTOF(timestr));
		StringCchCat(pszBuffer, cchMax, timestr);
		
		StringCchCat(pszBuffer, cchMax, TEXT(", "));
		len += 2;

		len += GetTimeFormat(LOCALE_USER_DEFAULT, 0, &time, NULL, timestr, COUNTOF(timestr));
		StringCchCat(pszBuffer, cchMax, timestr);
	}
}


HRESULT ReadFileData(
	__inout_opt HANDLE *phFile,
	__in_z_opt PCTSTR pszFileName,
	__out CFileData *pFileData,
	__out_opt UINT *puValidMask
)
{
	UINT bHasHandle;
	UINT bHasFileName;
	HANDLE hFile;
	
	bHasHandle = phFile && *phFile;
	bHasFileName = pszFileName != NULL;

	assert(bHasHandle ^ bHasFileName);
	assert(pFileData != NULL);

	if (puValidMask != NULL)
	{
		*puValidMask = 0;
	}

	if (bHasHandle)
	{
		hFile = *phFile;
	}
	else
	{
		hFile = HANDLES_Q(CreateFile(pszFileName, GENERIC_READ,
			FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
			NULL, OPEN_EXISTING, 0, NULL));
		if (hFile == INVALID_HANDLE_VALUE)
		{
			return HRESULT_FROM_WIN32(GetLastError());
		}
	}

	assert(hFile != NULL && hFile != INVALID_HANDLE_VALUE);

	LARGE_INTEGER liFileSize;
	if (GetFileSizeEx(hFile, &liFileSize))
	{
		pFileData->Size.Set(liFileSize.LowPart, liFileSize.HighPart);
		pFileData->SizeValid = TRUE;
		if (puValidMask)
		{
			*puValidMask |= VALID_DATA_SIZE;
		}
	}
	else
	{
		pFileData->Size.Set(0, 0);
		pFileData->SizeValid = FALSE;
	}

	if (GetFileTime(hFile, NULL, NULL, &pFileData->LastWrite))
	{
		if (puValidMask)
		{
			*puValidMask |= VALID_DATA_TIME;
		}
	}
	else
	{
		pFileData->LastWrite.dwLowDateTime = pFileData->LastWrite.dwHighDateTime = 0;
	}

	if (phFile != NULL)
	{
		*phFile = hFile;
	}
	else
	{
		HANDLES(CloseHandle(hFile));
	}

	return S_OK;
}


PCTSTR GetPluginFileName()
{
	PCTSTR pszBaseName = NULL;
	
	if (g_oTcFsPlugin.IsInitialized())
	{
		pszBaseName = g_oTcFsPlugin.GetPluginFileName();
	}
	else if (g_oTcPackPlugin.IsInitialized())
	{
		pszBaseName = g_oTcPackPlugin.GetPluginFileName();
	}
	else if (g_oTcListPlugin.IsInitialized())
	{
		pszBaseName = g_oTcListPlugin.GetPluginFileName();
	}
	else
	{
		assert(0);
	}

	return pszBaseName;
}


void FormatErrorText(
	__in HRESULT hrCode,
	__out_ecount_z(cchMax) TCHAR *pszBuffer,
	__in UINT cchMax
)
{
	UINT facility = HRESULT_FACILITY(hrCode);
	UINT code;
	HRESULT hr;
	PTSTR end;
	size_t remaining;

	if (facility == FACILITY_WIN32)
	{
		code = HRESULT_CODE(hrCode);

		hr = StringCchPrintfEx(pszBuffer, cchMax, &end,	&remaining, 0,
			_T("(%u) "), code);
	}
	else
	{
		code = hrCode;

		hr = StringCchPrintfEx(pszBuffer, cchMax, &end,	&remaining, 0,
			_T("(0x%08X) "), code);
	}

	if (SUCCEEDED(hr))
	{
		DWORD len = FormatMessage(
			FORMAT_MESSAGE_FROM_SYSTEM | FORMAT_MESSAGE_IGNORE_INSERTS,
			NULL,
			code,
			0,
			end,
			(DWORD)remaining,
			NULL);

		if (len > 0)
		{
			// trim CRLF
			end += len - 1;
			while (end > pszBuffer && _istspace(*end))
			{
				*end = _T('\0');
				--end;
			}
		}
		else
		{
			LoadString(GetLangInstance(), IDS_UNKERROR, end, (DWORD)remaining);
		}
	}	
}


HMODULE LoadLibraryWithAlteredSearchDirectory(
	__in LPCTSTR lpFileName
)
{
	HMODULE hModule;
	TCHAR szDllDirectory[MAX_PATH];
	PTSTR pszNamePart;

	hModule = LoadLibrary(lpFileName);
	if (hModule != NULL || GetLastError() != ERROR_MOD_NOT_FOUND)
	{
		return hModule;
	}

	if (!GetModuleFileName(g_hInstance, szDllDirectory, COUNTOF(szDllDirectory)))
	{
		return NULL;
	}

	pszNamePart = _tcsrchr(szDllDirectory, _T('\\'));
	if (pszNamePart == NULL)
	{
		return NULL;
	}

	*pszNamePart = _T('\0');

	if (!SetDllDirectory(szDllDirectory))
	{
		return NULL;
	}

	hModule = LoadLibrary(lpFileName);

	SetDllDirectory(NULL);

	return hModule;
}


int FsPathDepth(__in_z PCTSTR pszPath)
{
	PCTSTR pszSlash;
	int cLevel = 0;

	for (;;)
	{
		pszSlash = _tcschr(pszPath, _T('\\'));
		if (!pszSlash)
		{
			break;
		}

		++cLevel;

		pszPath = pszSlash + 1;
	}

	assert(cLevel > 0);
	return cLevel - 1;
}
