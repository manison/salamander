#include "precomp.h"
#include "resource.h"
#include "tcplug.h"
#include "tcfs.h"
#include "tcpack.h"
#include "tclist.h"
#include "shim.h"
#include "globals.h"
#include "utils.h"


#include "detectstrvm.h"
#include "tcdetectstrvm.h"


static const TCHAR INSTALL_INI[] = TEXT("pluginst.inf");
static const TCHAR INI_SECTION[] = TEXT("plugininstall");


#ifdef _WIN64
#	define WFX_PLATFORM_MASK	TEXT("*.wfx64")
#	define WCX_PLATFORM_MASK	TEXT("*.wcx64")
#	define WLX_PLATFORM_MASK	TEXT("*.wlx64")
#else
#	define WFX_PLATFORM_MASK	TEXT("*.wfx")
#	define WCX_PLATFORM_MASK	TEXT("*.wcx")
#	define WLX_PLATFORM_MASK	TEXT("*.wlx")
#endif


HRESULT UnzipArchive(
	__in HANDLE hZipFile,
	__in_z PCSTR pszDestPath
);


static HRESULT InstallZippedTcPlug(
	__in HANDLE hZipFile,
	__in_z PCTSTR pszDestPath
)
{
	HRESULT hr;

	hr = UnzipArchive(hZipFile, pszDestPath);

	return hr;
}


static void AppendExt(
	__out_ecount(cchMax) PTSTR pszBuffer,
	__in size_t cchMax,
	__in PCTSTR pszExt,
	__in size_t cchExt,
	__in bool bUseWildcards
)
{
	if (*pszBuffer != TEXT('\0'))
	{
		StringCchCat(pszBuffer, cchMax, TEXT(";"));
	}

	if (bUseWildcards)
	{
		StringCchCat(pszBuffer, cchMax, TEXT("*."));
	}
	StringCchCatN(pszBuffer, cchMax, pszExt, cchExt);
}


static bool ConvertExtensionListToSalamanderSyntax(
	__in_z PCTSTR pszList,
	__out_ecount(cchMax) PTSTR pszBuffer,
	__in size_t cchMax,
	__in bool bUseWildcards
)
{
	PCTSTR start;
	PCTSTR end;
	
	memset(pszBuffer, 0, cchMax * sizeof(TCHAR));

	for (start = pszList; (end = _tcschr(start, TEXT(','))) != NULL; start = end + 1)
	{
		AppendExt(pszBuffer, cchMax, start, end - start, bUseWildcards);
	}

	end = start + _tcslen(start);
	if (end != start)
	{
		AppendExt(pszBuffer, cchMax, start, end - start, bUseWildcards);
	}

	return true;
}


/// Processes the PLUGINST.INF file
/// http://www.ghisler.ch/board/viewtopic.php?t=5463
static HRESULT ProcessPluginstFile(
	__in_z PCTSTR pszPluginstFile
)
{
	TCHAR szDestFile[MAX_PATH];
	TCHAR szType[8];
	TCHAR *s;
#if _WIN64
	TCHAR *ext;
#endif

	StringCchCopy(szDestFile, COUNTOF(szDestFile), pszPluginstFile);
	s = (TCHAR *)SalamanderGeneral->SalPathFindFileName(szDestFile);
	if (s != NULL)
	{
		*s = TEXT('\0');
	}

	if (GetPrivateProfileString(INI_SECTION, TEXT("file"), NULL, s,
		COUNTOF(szDestFile) - (DWORD)(s - szDestFile), pszPluginstFile) == 0)
	{
		TRACE_E("Required entry 'file' does not exists in file " << pszPluginstFile);
		return HRESULT_FROM_WIN32(ERROR_INVALID_DATA);
	}

#if _WIN64
	ext = PathFindExtension(s);
	if (!(ext == NULL || *ext == '\0'))
	{

		int cchExt = lstrlen(ext);
		if (cchExt < 3 || lstrcmp(ext + cchExt - 2, "64") != 0)
		{
			StringCchCat(szDestFile, COUNTOF(szDestFile), "64");
		}
	}
#endif

	if (!SalamanderGeneral->FileExists(szDestFile))
	{
		TRACE_E("Entry 'file' in file " << pszPluginstFile << " refers to nonexistent file " << szDestFile);
		return HRESULT_FROM_WIN32(ERROR_INVALID_DATA);
	}

	if (GetPrivateProfileString(INI_SECTION, TEXT("type"), NULL, szType,
		COUNTOF(szType), pszPluginstFile) > 0)
	{
		if (_tcsicmp(szType, TEXT("wcx")) == 0)
		{
			// archiver plugin
			TCHAR szDefaultExts[256];

			if (GetPrivateProfileString(INI_SECTION,
				TEXT("defaultextension"), NULL, szDefaultExts,
				COUNTOF(szDefaultExts), pszPluginstFile) > 0)
			{
				if (ConvertExtensionListToSalamanderSyntax(
					szDefaultExts,
					g_szInstallExtensions,
					INSTEXT_LEN,
					false))
				{
					g_installExtenstionType = INSTEXT_ARCHIVER;
				}
			}
		}
		else if (_tcsicmp(szType, TEXT("wlx")) == 0)
		{
			// lister plugin
			if (SUCCEEDED(g_oTcListPlugin.Load(szDestFile)))
			{
				g_oShimMgr.ModuleLoaded(g_oTcListPlugin.GetHModule());

				if (SUCCEEDED(g_oTcListPlugin.Initialize()) &&
					SUCCEEDED(g_oTcListPlugin.SetDefaultParams()))
				{
					TCHAR szDetectString[2048];
					if (SUCCEEDED(g_oTcListPlugin.GetDetectString(
						szDetectString, COUNTOF(szDetectString))))
					{
						DetectFunctionTable::ExtractExtensions(
							szDetectString,
							g_szInstallExtensions,
							INSTEXT_LEN,
							true);
						g_installExtenstionType = INSTEXT_VIEWER;
					}
				}
			}
		}
	}
	
	return S_OK;
}


static HRESULT InstallTcPlug()
{
	// ask the user if she wants to install a new plugin
	TCHAR szMessage[512];

	LoadString(GetLangInstance(), IDS_INSTALLQUESTION, szMessage, COUNTOF(szMessage));	
	if (SalamanderGeneral->SalMessageBox(
		GetMsgBoxParentHWND(),
		szMessage,
		GetMsgBoxCaption(),
		MSGBOX_QUESTION | MSGBOXEX_ICONQUESTION) != DIALOG_YES)
	{
		return HRESULT_FROM_WIN32(ERROR_FILE_NOT_FOUND);
	}

	OPENFILENAME ofn = {0, };
	TCHAR szDestPath[MAX_PATH];
	TCHAR szFileName[MAX_PATH] = {0, };
	TCHAR szFilter[512];
	TCHAR szPath[MAX_PATH];
	TCHAR *s;

	GetModuleFileName(g_hInstance, szDestPath, COUNTOF(szDestPath));
	s = PathFindFileName(szDestPath);
	if (s != NULL)
	{
		*s = TEXT('\0');
	}

	// prepare filter
	LoadString(GetLangInstance(),
#ifdef _WIN64
		IDS_COMMONFILTER64,
#else
		IDS_COMMONFILTER,
#endif
		szFilter, COUNTOF(szFilter));
	s = szFilter;
	while (*s)
	{
		if (*s == TEXT('|'))
		{
			*s = TEXT('\0');
		}
		++s;
	}

	ofn.lStructSize = sizeof(ofn);
	ofn.hwndOwner = SalamanderGeneral->GetMsgBoxParent();
	ofn.lpstrFilter = szFilter;
	ofn.lpstrFile = szFileName;
	ofn.nMaxFile = COUNTOF(szFileName);
	ofn.lpstrInitialDir = szDestPath;
	ofn.Flags = OFN_DONTADDTORECENT | OFN_EXPLORER | OFN_FILEMUSTEXIST | OFN_HIDEREADONLY;
	if (!SalamanderGeneral->SafeGetOpenFileName(&ofn))
	{
		return HRESULT_FROM_WIN32(ERROR_CANCELLED);
	}

	HANDLE hFile;
	hFile = CreateFile(ofn.lpstrFile, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL);
	if (hFile == INVALID_HANDLE_VALUE)
	{
		return HRESULT_FROM_WIN32(GetLastError());
	}

	HRESULT hr = S_OK;
	DWORD dwRead;
	WORD wSignature;
	ReadFile(hFile, &wSignature, sizeof(wSignature), &dwRead, NULL);
	if (wSignature == 'ZM' || wSignature == 'EP')
	{
		// MZ or PE executable
		
		// copy the plugin itself
		StringCchCopy(szPath, COUNTOF(szPath), szDestPath);
		s = (TCHAR *)SalamanderGeneral->SalPathFindFileName(ofn.lpstrFile);
		SalamanderGeneral->SalPathAppend(szPath, s, COUNTOF(szPath));
		if (!CopyFile(ofn.lpstrFile, szPath, TRUE))
		{
			hr = HRESULT_FROM_WIN32(GetLastError());
		}

		// copy pluginst.inf if exists
		s = (TCHAR *)SalamanderGeneral->SalPathFindFileName(ofn.lpstrFile);
		assert(s != NULL);
		if (s != NULL)
		{
			StringCchCopy(s, MAX_PATH - (s - ofn.lpstrFile), INSTALL_INI);			
			if (SalamanderGeneral->FileExists(ofn.lpstrFile))
			{
				StringCchCopy(szPath, COUNTOF(szPath), szDestPath);
				SalamanderGeneral->SalPathAppend(szPath, INSTALL_INI, COUNTOF(szPath));
				if (!CopyFile(ofn.lpstrFile, szPath, FALSE))
				{
					hr = HRESULT_FROM_WIN32(GetLastError());
				}
			}
		}
	}
	else if (wSignature == 'KP')
	{
		// PK ZIP
		SetFilePointer(hFile, 0, NULL, FILE_BEGIN); // return to the beginning of the file
		hr = InstallZippedTcPlug(hFile, szDestPath);
	}
	else
	{
		hr = HRESULT_FROM_WIN32(ERROR_INVALID_DATA);
	}

	CloseHandle(hFile);

	if (SUCCEEDED(hr))
	{
		StringCchCopy(szPath, COUNTOF(szPath), szDestPath);
		SalamanderGeneral->SalPathAppend(szPath, INSTALL_INI, COUNTOF(szPath));
		if (SalamanderGeneral->FileExists(szPath))
		{						
			hr = ProcessPluginstFile(szPath);
			hr = S_OK;
		}
	}

	return hr;
}


static HRESULT FindFirstSuitable(LPCTSTR pszMask, LPTSTR pszFileName, UINT cchMax)
{
	HANDLE hFind;
	WIN32_FIND_DATA wfd;

	hFind = HANDLES_Q(FindFirstFile(pszMask, &wfd));
	if (hFind == INVALID_HANDLE_VALUE)
		return HRESULT_FROM_WIN32(GetLastError());
	HANDLES(FindClose(hFind));

	StringCchCopy(pszFileName, cchMax, wfd.cFileName);

	return S_OK;
}


HRESULT InitializeTcPlug()
{
	TCHAR szPath[MAX_PATH];
	LPTSTR pszFileName;
	HRESULT hr;
	int iTry;

	if (!GetModuleFileName(g_hInstance, szPath, COUNTOF(szPath)))
		return E_FAIL;

	pszFileName = PathFindFileName(szPath);
	if (!pszFileName)
		return E_FAIL;

	for (iTry = 0; iTry < 2; iTry++)
	{	
		// Try WFX (file system) plugin first
		StringCchCopy(pszFileName, COUNTOF(szPath) - (pszFileName - szPath),
			WFX_PLATFORM_MASK);
		hr = FindFirstSuitable(szPath, pszFileName, COUNTOF(szPath) - (DWORD)(pszFileName - szPath));
		if (SUCCEEDED(hr))
		{
			hr = g_oTcFsPlugin.Load(szPath);
			if (SUCCEEDED(hr)) {
				g_oShimMgr.ModuleLoaded(g_oTcFsPlugin.GetHModule());
				hr = g_oTcFsPlugin.Initialize();
				if (SUCCEEDED(hr)) {
					g_oTcFsPlugin.SetDefaultParams();
				}
			}	
		}
		else
		{
			// Next try WCX (packer) plugin
			StringCchCopy(pszFileName, COUNTOF(szPath) - (pszFileName - szPath),
				WCX_PLATFORM_MASK);
			hr = FindFirstSuitable(szPath, pszFileName, COUNTOF(szPath) - (DWORD)(pszFileName - szPath));
			if (SUCCEEDED(hr))
			{
				hr = g_oTcPackPlugin.Load(szPath);
				if (SUCCEEDED(hr)) {
					g_oShimMgr.ModuleLoaded(g_oTcPackPlugin.GetHModule());
					hr = g_oTcPackPlugin.Initialize();
					if (SUCCEEDED(hr)) {
						g_oTcPackPlugin.SetDefaultParams();
					}
				}
			}
			else
			{
				// Next try WLX (lister) plugin
				StringCchCopy(pszFileName, COUNTOF(szPath) - (pszFileName - szPath),
					WLX_PLATFORM_MASK);
				hr = FindFirstSuitable(szPath, pszFileName, COUNTOF(szPath) - (DWORD)(pszFileName - szPath));
				
				// lister plugin may have been already
				// initialized during installation
				// (see ProcessPluginstFile)
				if (SUCCEEDED(hr) && !g_oTcListPlugin.IsInitialized())
				{
					hr = g_oTcListPlugin.Load(szPath);
					if (SUCCEEDED(hr)) {
						g_oShimMgr.ModuleLoaded(g_oTcListPlugin.GetHModule());
						hr = g_oTcListPlugin.Initialize();
						if (SUCCEEDED(hr)) {
							g_oTcListPlugin.SetDefaultParams();
						}
					}
				}
			}
		}

		if (iTry == 0 && hr == HRESULT_FROM_WIN32(ERROR_FILE_NOT_FOUND))
		{
			hr = InstallTcPlug();
			if (FAILED(hr))
			{
				// Failed to install a plugin.
				break;
			}
			else
			{
				// Some plugin installed successfully,
				// try once more to initialize it.

				BOOL bSaveOnExit;

				if (SalamanderGeneral->GetConfigParameter(SALCFG_SAVEONEXIT,
					&bSaveOnExit, sizeof(bSaveOnExit), NULL) && !bSaveOnExit)
				{
					// Remind user to save the configuration because she has
					// the automatic save on exit disabled.
					TCHAR szMessage[512];

					LoadString(GetLangInstance(), IDS_SAVECFG, szMessage, COUNTOF(szMessage));	
					SalamanderGeneral->SalMessageBox(
						GetMsgBoxParentHWND(),
						szMessage,
						GetMsgBoxCaption(),
						MSGBOX_INFO | MSGBOXEX_ICONINFORMATION);
				}
			}
		}
		else
		{
			break;
		}
	}

	return hr;
}


HRESULT UninitializeTcPlug()
{
	HMODULE hPluginMod;
	
	if (g_oTcFsPlugin.IsInitialized()) {
		g_oTcFsPlugin.DisconnectIfNeeded(NULL);
		hPluginMod = g_oTcFsPlugin.GetHModule();
		g_oShimMgr.ModuleUnloading(hPluginMod);
		g_oTcFsPlugin.Unload();
		g_oShimMgr.ModuleUnloaded(hPluginMod);
	}

	if (g_oTcPackPlugin.IsInitialized()) {
		hPluginMod = g_oTcPackPlugin.GetHModule();
		g_oShimMgr.ModuleUnloading(hPluginMod);
		g_oTcPackPlugin.Unload();
		g_oShimMgr.ModuleUnloaded(hPluginMod);
	}

	if (g_oTcListPlugin.IsInitialized()) {
		hPluginMod = g_oTcListPlugin.GetHModule();
		g_oShimMgr.ModuleUnloading(hPluginMod);
		g_oTcListPlugin.Unload();
		g_oShimMgr.ModuleUnloaded(hPluginMod);
	}

	return S_OK;
}
