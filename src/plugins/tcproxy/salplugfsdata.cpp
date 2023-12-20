#include "precomp.h"
#include "salplug.h"
#include "resource.h"
#include "tcfs.h"
#include "globals.h"
#include "utils.h"


CPluginFSDataInterface::CPluginFSDataInterface(LPCTSTR pszPath)
{
	StringCchCopy(m_szPath, COUNTOF(m_szPath), pszPath);
	SalamanderGeneral->SalPathAddBackslash(m_szPath, COUNTOF(m_szPath));
	m_pszNamePart = m_szPath + _tcslen(m_szPath);
}


CPluginFSDataInterface::~CPluginFSDataInterface()
{

}


BOOL WINAPI CPluginFSDataInterface::CallReleaseForFiles()
{
	return FALSE;
}


BOOL WINAPI CPluginFSDataInterface::CallReleaseForDirs()
{
	return FALSE;
}


void WINAPI
CPluginFSDataInterface::ReleasePluginData(
	CFileData &file,
	BOOL isDir
)
{

}


void WINAPI
CPluginFSDataInterface::GetFileDataForUpDir(
	const char *archivePath,
	CFileData &upDir
)
{

}


BOOL WINAPI
CPluginFSDataInterface::GetFileDataForNewDir(
	const char *dirName,
	CFileData &dir
)
{
	return FALSE;
}


HIMAGELIST WINAPI
CPluginFSDataInterface::GetSimplePluginIcons(int iconSize)
{
	return g_himlSimpleIcons;
}


BOOL WINAPI
CPluginFSDataInterface::HasSimplePluginIcon(
	CFileData &file,
	BOOL isDir
)
{
	return FALSE;
}


HRESULT CPluginFSDataInterface::ExtractCustomIcon(
	LPCTSTR pszPath,
	UINT uFlags,
	HICON *phIcon
)
{
	HRESULT hr;

	// plugin may change path, give it just a copy of the string
	TCHAR szPathCopy[MAX_PATH];
	StringCchCopy(szPathCopy, COUNTOF(szPathCopy), pszPath);

	hr = g_oTcFsPlugin.ExtractCustomIcon(szPathCopy, uFlags, phIcon);
	if (hr == TC_E_EXTRACTICODELAYED)
	{
		HICON hIcoTmp = *phIcon;
		HRESULT hr2;

		StringCchCopy(szPathCopy, COUNTOF(szPathCopy), pszPath);
		hr2 = g_oTcFsPlugin.ExtractCustomIcon(szPathCopy, uFlags | FS_ICONFLAG_BACKGROUND, phIcon);

		if (SUCCEEDED(hr2))
		{
			hr = hr2;

			// we got delayed icon, destroy the immediate icon if
			// we should do it and the icon was actually returned
			if (hr == S_OK && hIcoTmp != NULL)
			{
				DestroyIcon(hIcoTmp);
			}
		}
	}

	return hr;
}


HICON WINAPI
CPluginFSDataInterface::GetPluginIcon(
	const CFileData *file,
	int iconSize,
	BOOL &destroyIcon
)
{
	HICON hIcon = NULL;
	HRESULT hr;
	UINT flags = 0;

	destroyIcon = FALSE;
	
	StringCchCopy(m_pszNamePart, COUNTOF(m_szPath) - (m_pszNamePart - m_szPath),
		file->Name);

	if (iconSize == SALICONSIZE_16)
		flags |= FS_ICONFLAG_SMALL;


	hr = ExtractCustomIcon(m_szPath, flags, &hIcon);

	// some plugins return success but actually don't provide any icon
	if (SUCCEEDED(hr) && hIcon == NULL)
	{
		hr = HRESULT_FROM_WIN32(ERROR_CALL_NOT_IMPLEMENTED);
	}
		
	if (hr == S_OK || hr == TC_S_ICONODESTROY) {
		HICON hOriginalIcon = hIcon;
		int size;
		switch (iconSize)
		{
			case SALICONSIZE_16:
				size = 16;
				break;
			case SALICONSIZE_48:
				size = 48;
				break;
			default:
				assert(0);
				// fallthru
			case SALICONSIZE_32:
				size = 32;
				break;
		}
		hIcon = (HICON)CopyImage(hOriginalIcon, IMAGE_ICON, size, size,
			LR_COPYFROMRESOURCE | LR_COPYRETURNORG | (hr == S_OK ? LR_COPYDELETEORG : 0));
		assert(hIcon != NULL);
		if (hIcon != hOriginalIcon)
		{
			// CopyImage created new icon, needs to be always destroyed
			destroyIcon = TRUE;
		}
		else
		{
			// the original icon was already the best match,
			// see what the TCFS plugin wants us to do with it
			destroyIcon = (hr != TC_S_ICONODESTROY);
		}
	} else if (hr == TC_E_USEDEFAULTICO ||
		hr == HRESULT_FROM_WIN32(ERROR_CALL_NOT_IMPLEMENTED))
	{
		SHFILEINFO sfi;

		if (SHGetFileInfo(m_pszNamePart, file->Attr, &sfi, sizeof(SHFILEINFO),
			SHGFI_USEFILEATTRIBUTES | 
			SHGFI_ICON |
			((iconSize == SALICONSIZE_16) ? SHGFI_SMALLICON : SHGFI_LARGEICON)))
		/*if (SalamanderGeneral->GetFileIcon(m_pszNamePart, FALSE, &hIcon,
			iconSize))*/
		{
			hIcon = sfi.hIcon;
			destroyIcon = TRUE;
		} else {
			hIcon = NULL;
		}
	} else if (hr == TC_E_EXTRACTICODELAYED) {
		// we should not reach here, delayed icons are now processed
		// in ExtractCustomIcon wrapper method
		assert(0);
	}

	if (!hIcon) {
		// could not get icon any other way, return simple icon
		destroyIcon = TRUE;
		hIcon = ImageList_GetIcon(g_himlSimpleIcons,
			(file->Attr & FILE_ATTRIBUTE_DIRECTORY) ? IMGI_SIMPLE_DIR : IMGI_SIMPLE_FILE,
			ILD_TRANSPARENT);
	}

	return hIcon;
}


int WINAPI
CPluginFSDataInterface::CompareFilesFromFS(
	const CFileData *file1,
	const CFileData *file2
)
{
	return strcmp(file1->Name, file2->Name);
}


void WINAPI
CPluginFSDataInterface::SetupView(
	BOOL leftPanel,
	CSalamanderViewAbstract *view,
	const char *archivePath,
	const CFileData *upperDir
)
{
	view->GetTransferVariables(
		g_transferFileData,
		g_transferIsDir,
		g_transferBuffer,
		g_transferLen,
		g_transferRowData,
		g_transferPluginDataIface,
		g_transferActCustomData);

	view->SetPluginSimpleIconCallback(PluginSimpleIconCallback);
}


void WINAPI
CPluginFSDataInterface::ColumnFixedWidthShouldChange(
	BOOL leftPanel,
	const CColumn *column,
	int newFixedWidth
)
{

}


void WINAPI
CPluginFSDataInterface::ColumnWidthWasChanged(
	BOOL leftPanel,
	const CColumn *column,
	int newWidth
)
{

}


BOOL WINAPI
CPluginFSDataInterface::GetInfoLineContent(
	int panel,
	const CFileData *file,
	BOOL isDir,
	int selectedFiles,
	int selectedDirs,
	BOOL displaySize,
	const CQuadWord &selectedSize,
	char *buffer,
	DWORD *hotTexts,
	int &hotTextsCount
)
{
	return FALSE;
}


BOOL WINAPI
CPluginFSDataInterface::CanBeCopiedToClipboard()
{
	return FALSE;
}


BOOL WINAPI
CPluginFSDataInterface::GetByteSize(
	const CFileData *file,
	BOOL isDir,
	CQuadWord *size
)
{
	return FALSE;
}


BOOL WINAPI
CPluginFSDataInterface::GetLastWriteDate(
	const CFileData *file,
	BOOL isDir,
	SYSTEMTIME *date
)
{	
	if (IsValidFiletime(&file->LastWrite)) {
		SYSTEMTIME st;
		FILETIME ftLocal;
		BOOL bOk;
		bOk = FileTimeToLocalFileTime(&file->LastWrite, &ftLocal);
		assert(bOk);
		bOk = FileTimeToSystemTime(&ftLocal, &st);
		assert(bOk);
		date->wDay = st.wDay;
		date->wDayOfWeek = st.wDayOfWeek;
		date->wMonth = st.wMonth;
		date->wYear = st.wYear;
		return TRUE;
	}
	
	return FALSE;
}

BOOL WINAPI
CPluginFSDataInterface::GetLastWriteTime(
	const CFileData *file,
	BOOL isDir,
	SYSTEMTIME *time
)
{
	if (IsValidFiletime(&file->LastWrite)) {
		SYSTEMTIME st;
		FILETIME ftLocal;
		FileTimeToLocalFileTime(&file->LastWrite, &ftLocal);
		FileTimeToSystemTime(&ftLocal, &st);
		time->wHour = st.wHour;
		time->wMilliseconds = st.wMilliseconds;
		time->wMinute = st.wMinute;
		time->wSecond = st.wSecond;
		return TRUE;
	}
	
	return FALSE;
}


/*static*/ int WINAPI
CPluginFSDataInterface::PluginSimpleIconCallback()
{
	return *g_transferIsDir ? 0 : 1;
}
