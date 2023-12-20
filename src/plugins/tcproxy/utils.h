#pragma once


void CreateSalFsName(
	LPTSTR pszOutputName,
	size_t cchOutputName,
	LPCTSTR pszInputName
);


HRESULT WinFindDataToSalFileData(CFileData &file, const WIN32_FIND_DATA &find);


void FreeSalFileData(CFileData &file);


bool IsValidFiletime(const FILETIME *ft);


int RightTrimFileName(TCHAR *pszName, int cchName);


/// Cuts-off characters that are not valid in file name.
/// \param cchName Length of the name, or -1 if the name is nul-terminated.
/// \return Returns new length of the trimmed name.
static inline int MakeValidFileName(TCHAR *pszName, int cchName)
{
	return RightTrimFileName(pszName, cchName);
}


void NotImplementedMsgBox(LPCTSTR pszFmt, ...);


INT_PTR DoMessageBox(
	HWND hWndParent,
	LPCTSTR pszText,
	LPCTSTR pszCaption,
	UINT uFlags
);


HWND GetMsgBoxParentHWND();


BOOL PathIsExeA(const char *pszPath);


/// Prepends one string before another.
/// \param pszEnd Pointer to the end of the buffer, where to prepend the string.
/// \param pszStart Pointer to the beginning of the buffer.
/// \param pszPrepend String to prepend.
/// \return Pointer to the end of the buffer after prepending.
LPTSTR StrPrepend(LPTSTR pszEnd, LPTSTR pszStart, LPCTSTR pszPrepend);


/// \param uValidFields One or more VALID_DATA_xxx flags.
void FormatFileData(
	__in const CFileData *pFile,
	__out_ecount(cchMax) PTSTR pszBuffer,
	__in size_t cchMax,
	__in UINT uValidFields
);


/// Reads file size and file time into the CFileData structure.
/// \param phFile Optional pointer to the file HANDLE. In case the param
///        is NULL or it points to NULL file handle, the pszFileName
///        parameter must be valid. If the parameter points to the NULL
///        file handle, the function will not close the file handle and
///        will put it into the variable pointer to by the phFile param.
/// \param pszFileName File name. If the phFile points to non NULL handle,
///        this parameter must be NULL.
/// \param pFileData After successful return it will be filled with
///        information read.
/// \param puValidMask If not NULL if will contain combination of
///        VALID_DATA_xxx flags indicating which fields were set.
/// \return If the function succeeds, the return value is S_OK.
HRESULT ReadFileData(
	__inout_opt HANDLE *phFile,
	__in_z_opt PCTSTR pszFileName,
	__out CFileData *pFileData,
	__out_opt UINT *puValidMask
);


PCTSTR GetPluginFileName();


void FormatErrorText(
	__in HRESULT hr,
	__out_ecount_z(cchMax) TCHAR *pszBuffer,
	__in UINT cchMax
);


static inline bool IsDisplayableError(HRESULT hr)
{
	return hr != HRESULT_FROM_WIN32(ERROR_CANCELLED);
}


int FsPathDepth(__in_z PCTSTR pszPath);
