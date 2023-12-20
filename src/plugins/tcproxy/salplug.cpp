#include "precomp.h"
#include "resource.h"
#include "tcfs.h"
#include "tcpack.h"
#include "tclist.h"
#include "salplug.h"
#include "tcplug.h"
#include "globals.h"
#include "verinfo.h"
#include "crypt.h"
#include "utils.h"
#include "thunk.h"


#define USE_FAKE_TC_WINDOW		1


static const TCHAR CFG_CRYPTSTG_KEYNAME[] = _T("Crypt Storage");


// handle to the image list containing simple file icons
HIMAGELIST g_himlSimpleIcons;


#if USE_FAKE_TC_WINDOW
// fake TC main window for plugins that require it
static HWND g_hFakeTcWnd;


static LRESULT CALLBACK FakeTcWndProc(HWND hWnd, UINT uMsg, WPARAM wParam, LPARAM lParam)
{
	/*TCHAR szMsg[64];
	_stprintf(szMsg, _T("0x%04X"), uMsg);
	TRACE_I(szMsg);*/

#if 0
	switch (uMsg)
	{
		case WM_SETFOCUS:
			TRACE_I("FakeTcWnd: WM_SETFOCUS");
			break;

		case WM_ACTIVATE:
			TRACE_I("FakeTcWnd: WM_ACTIVATE");
			break;

		case WM_ACTIVATEAPP:
			//BringWindowToTop(SalamanderGeneral->GetMainWindowHWND());
			//SwitchToThisWindow(SalamanderGeneral->GetMainWindowHWND(), FALSE);
			//ShowWindow(SalamanderGeneral->GetMainWindowHWND(), SW_SHOW);
			//SetFocus(SalamanderGeneral->GetMainWindowHWND());
			//SetWindowPos(hWnd, HWND_BOTTOM, 0,0,0,0, SWP_NOMOVE | SWP_NOSIZE);
			//TRACE_I("FakeTcWnd: WM_ACTIVATEAPP");
			break;

		case WM_WINDOWPOSCHANGING:
		{
			WINDOWPOS *pPos = (WINDOWPOS *)lParam;
			pPos->hwndInsertAfter = SalamanderGeneral->GetMainWindowHWND();
			pPos->flags |= SWP_NOACTIVATE;
			//SetWindowPos(SalamanderGeneral->GetMainWindowHWND(), NULL, 0, 0, 0, 0, SWP_SHOWWINDOW | SWP_NOMOVE | SWP_NOSIZE);
			//SwitchToThisWindow(SalamanderGeneral->GetMainWindowHWND(), FALSE);
			//BringWindowToTop(SalamanderGeneral->GetMainWindowHWND());
			return 0;
		}
	}
#endif

	return DefWindowProc(hWnd, uMsg, wParam, lParam);
}
#endif // USE_FAKE_TC_WINDOW

bool InitPlugin()
{
	assert(g_himlSimpleIcons == NULL);

	HICON hIco;

	g_himlSimpleIcons = ImageList_Create(
		16, 16,
		ILC_MASK | SalamanderGeneral->GetImageListColorFlags(),
		2, 0);
	if (g_himlSimpleIcons == NULL) {
		TRACE_E("Unable to create image list.");
		return false;
	}
	
	ImageList_SetImageCount(g_himlSimpleIcons, 2); // inicializace
	ImageList_SetBkColor(g_himlSimpleIcons,
		SalamanderGeneral->GetCurrentColor(SALCOL_ITEM_BK_NORMAL));

	hIco = SalamanderGeneral->GetSalamanderIcon(SALICON_DIRECTORY, SALICONSIZE_16);
	assert(hIco);
	ImageList_ReplaceIcon(g_himlSimpleIcons, IMGI_SIMPLE_DIR, hIco);
	DestroyIcon(hIco);
	hIco = SalamanderGeneral->GetSalamanderIcon(SALICON_NONASSOCIATED, SALICONSIZE_16);
	assert(hIco);
	ImageList_ReplaceIcon(g_himlSimpleIcons, IMGI_SIMPLE_FILE, hIco);
	DestroyIcon(hIco);

	// Create unique name for WinLib
	TCHAR szUnique[64];
	StringCchPrintf(szUnique, COUNTOF(szUnique), _T("TC%X"), g_hInstance);

	if (!InitializeWinLib(szUnique, g_hInstance))
	{
		ImageList_Destroy(g_himlSimpleIcons);
		g_himlSimpleIcons = NULL;
		return false;
	}

#if USE_FAKE_TC_WINDOW
	// some plugins require TC main window to exist
	// fake some window here
	WNDCLASS wc;
	memset(&wc, 0, sizeof(WNDCLASS));
	wc.style = CS_DBLCLKS;
	wc.lpfnWndProc = FakeTcWndProc;
	wc.hInstance = g_hInstance;
	wc.lpszClassName = TEXT("TTOTAL_CMD");
	if (!RegisterClass(&wc)) {
		ImageList_Destroy(g_himlSimpleIcons);
		g_himlSimpleIcons = NULL;
	}
	g_hFakeTcWnd = CreateWindowEx(
		WS_EX_TOOLWINDOW, // this moves the window out of the taskbar
		wc.lpszClassName,
		TEXT("Total Commander 6.51"),
		WS_POPUP,
		GetSystemMetrics(SM_CXSCREEN) / 2,
		GetSystemMetrics(SM_CYSCREEN) / 2,
		0, 0,
		NULL, NULL,
		g_hInstance,
		NULL);
	if (!g_hFakeTcWnd) {
		ReleaseWinLib(g_hInstance);
		UnregisterClass(wc.lpszClassName, g_hInstance);
		ImageList_Destroy(g_himlSimpleIcons);
		g_himlSimpleIcons = NULL;
		return false;
	}
	ShowWindow(g_hFakeTcWnd, SW_SHOWNA);
	//SetWindowPos(g_hFakeTcWnd, HWND_BOTTOM, 0, 0, 0, 0, SW_SHOWNA | SWP_NOMOVE | SWP_NOSIZE);
#endif // USE_FAKE_TC_WINDOW

	g_hCacheLock = HANDLES(CreateEvent(NULL, TRUE, FALSE, NULL));

	return true;
}


void ReleasePlugin()
{
	ReleaseWinLib(g_hInstance);
	
	assert(g_himlSimpleIcons != NULL);
	ImageList_Destroy(g_himlSimpleIcons);
	g_himlSimpleIcons = NULL;
	
#if USE_FAKE_TC_WINDOW
	DestroyWindow(g_hFakeTcWnd);
	g_hFakeTcWnd = NULL;
	UnregisterClass(TEXT("TTOTAL_CMD"), g_hInstance);
#endif

	HANDLES(CloseHandle(g_hCacheLock));
	g_hCacheLock = NULL;
}


struct PLUGIN_ICONS
{
	HICON hicoDefault;	///< TC proxy default icon.
	HICON hicoTc;		///< Icon extracted from the TC addon.

	PLUGIN_ICONS()
	{
		hicoDefault = hicoTc = NULL;
	}

	bool Load()
	{
		UINT cIco;
		LPCTSTR pszFileName;

		if (g_oTcFsPlugin.IsInitialized())
		{
			pszFileName = g_oTcFsPlugin.GetPluginPath();
		}
		else if (g_oTcPackPlugin.IsInitialized())
		{
			pszFileName = g_oTcPackPlugin.GetPluginPath();
		}
		else if (g_oTcListPlugin.IsInitialized())
		{
			pszFileName = g_oTcListPlugin.GetPluginPath();
		}
		else
		{
			assert(0);
			return NULL;
		}

		cIco = ExtractIconEx(pszFileName, 0, NULL, &hicoTc, 1);
		hicoDefault = (HICON)HANDLES(LoadImage(g_hInstance, MAKEINTRESOURCE(IDI_MAIN), IMAGE_ICON, 16, 16, 0));

		return hicoDefault != NULL; // at least the default icon must be loaded
	}

	void Destroy()
	{
		if (hicoDefault != NULL)
		{
			HANDLES(DestroyIcon(hicoDefault));
			hicoDefault = NULL;
		}

		if (hicoTc != NULL)
		{
			DestroyIcon(hicoTc);
			hicoTc = NULL;
		}
	}

	int GetIconCount() const
	{
		int c = 0;
		if (hicoDefault)
			++c;
		if (hicoTc)
			++c;
		return c;
	}
};


static CGUIIconListAbstract * CreatePluginIconList(int &iIcon)
{
	PLUGIN_ICONS icons;
	CGUIIconListAbstract *pIconList;
	bool bOk = false;

	if (!icons.Load())
		return NULL;

	assert(SalamanderVersion >= 25); 
	
	pIconList = SalamanderGUI->CreateIconList();
	// Icon list is created on Salamander's heap, so this operation
	// should not fail.
	assert(pIconList != NULL);

	if (pIconList->Create(16, 16, icons.GetIconCount()))
	{
		if (pIconList->ReplaceIcon(0, icons.hicoDefault))
		{
			bOk = true;

			if (icons.hicoTc && !pIconList->ReplaceIcon(1, icons.hicoTc))
			{
				bOk = false;
			}
		}
	}

	// If no icon extracted from TC plugin, then use default (index 0),
	// otherwise use the specific icon (index 1).
	iIcon = icons.hicoTc ? 1 : 0;
	icons.Destroy();

	if (!bOk)
	{
		iIcon = -1;
		SalamanderGUI->DestroyIconList(pIconList);
		return NULL;
	}

	return pIconList;
}


void WINAPI
CPluginInterface::About(HWND hParent)
{
	MSGBOXEX_PARAMS msgparms = {0,};
	VERINFO verinfo;
	TCHAR szMessage[512];

	TCHAR szLocalizedName[128];
	LoadString(GetLangInstance(), IDS_LOCALIZEDNAME, szLocalizedName, COUNTOF(szLocalizedName));

	TCHAR szLocalizedDescription[256];
	LoadString(GetLangInstance(), IDS_DESCRIPTION, szLocalizedDescription, COUNTOF(szLocalizedDescription));

	if (!GetVerInfo(verinfo))
		return;
	
	StringCchCopy(szMessage, COUNTOF(szMessage), szLocalizedName);
	StringCchCat(szMessage, COUNTOF(szMessage), TEXT("\r\n"));
	StringCchCat(szMessage, COUNTOF(szMessage), verinfo.szVersion);
	StringCchCat(szMessage, COUNTOF(szMessage), TEXT("\r\n\r\n"));
	StringCchCat(szMessage, COUNTOF(szMessage), verinfo.szCopyright);
	StringCchCat(szMessage, COUNTOF(szMessage), TEXT("\r\n\r\n"));
	StringCchCat(szMessage, COUNTOF(szMessage), szLocalizedDescription);

	msgparms.HParent = hParent;
	msgparms.Text = szMessage;
	msgparms.Caption = GetMsgBoxCaption();
	msgparms.HIcon = HANDLES(LoadIcon(g_hInstance, MAKEINTRESOURCE(IDI_MAIN)));
	msgparms.Flags = MB_OK | MB_ICONINFORMATION | MSGBOXEX_SILENT;

	SalamanderGeneral->SalMessageBoxEx(&msgparms);

	HANDLES(DestroyIcon(msgparms.HIcon));
}


BOOL WINAPI
CPluginInterface::Release(HWND parent, BOOL force)
{
	CALL_STACK_MESSAGE2("CPluginInterface::Release(, %d)", force);
	BOOL ret = TRUE;

	SalamanderGeneral->UnlockFileInCache(g_hCacheLock);

	// remove temporary files that may have the plugin used
	TCHAR szRoot[MAX_PATH];
	StringCchCopy(szRoot, COUNTOF(szRoot), g_szAssignedFSName);
	StringCchCat(szRoot, COUNTOF(szRoot), TEXT(":"));
	SalamanderGeneral->RemoveFilesFromCache(szRoot);
	
	ReleasePlugin();
	ret = SUCCEEDED(UninitializeTcPlug()) || force;

	FreeThunkPool();
	
	return ret;
}


static void LoadOrSavePasswords(
	HWND hWndParent,
	HKEY hKey,
	CSalamanderRegistryAbstract *registry,
	BOOL bSave
)
{
	HRESULT hr = S_FALSE;
	extern CCryptConfig g_oCryptConfig;

	if (bSave && g_oCryptConfig.GetItemCount() == 0)
	{
		// nothing to save
		return;
	}
	
	HKEY hkCryptStg = NULL;
	if (bSave)
	{
		if (registry->CreateKey(hKey, CFG_CRYPTSTG_KEYNAME, hkCryptStg))
		{
			hr = g_oCryptConfig.Save(hkCryptStg, registry);
		}
	}
	else
	{
		if (registry->OpenKey(hKey, CFG_CRYPTSTG_KEYNAME, hkCryptStg))
		{
			hr = g_oCryptConfig.Load(hkCryptStg, registry);
		}
	}

	if (hkCryptStg != NULL)
	{
		registry->CloseKey(hkCryptStg);
	}

	assert(SUCCEEDED(hr));
}


void WINAPI
CPluginInterface::LoadConfiguration(HWND parent, HKEY regKey, CSalamanderRegistryAbstract *registry)
{
	CALL_STACK_MESSAGE1("CPluginInterface::LoadConfiguration(, ,)");

	HKEY hkPlugin;

	if (regKey != NULL && registry->OpenKey(regKey, GetPluginFileName(), hkPlugin))
	{
		LoadOrSavePasswords(parent, hkPlugin, registry, FALSE);

		registry->CloseKey(hkPlugin);
	}
}


void WINAPI
CPluginInterface::SaveConfiguration(
	HWND parent,
	HKEY regKey,
	CSalamanderRegistryAbstract *registry
)
{
	CALL_STACK_MESSAGE1("CPluginInterface::SaveConfiguration(, ,)");

	assert(regKey != NULL);

	HKEY hkPlugin;

	if (registry->CreateKey(regKey, GetPluginFileName(), hkPlugin))
	{
		LoadOrSavePasswords(parent, hkPlugin, registry, TRUE);

		registry->CloseKey(hkPlugin);
	}
}


void WINAPI
CPluginInterface::Configuration(HWND parent)
{
	CALL_STACK_MESSAGE1("CPluginInterface::Configuration()");	
}


void WINAPI
CPluginInterface::Connect(HWND parent, CSalamanderConnectAbstract *salamander)
{
	TCHAR szFileMenu[MAX_PATH];
	int iIcon = -1;
	bool bIconsOk = false;
	
	CALL_STACK_MESSAGE1("CPluginInterface::Connect(,)");

	szFileMenu[0] = TEXT('\t');
	szFileMenu[1] = TEXT('\0');
	g_oTcFsPlugin.GetRootName(&szFileMenu[1], COUNTOF(szFileMenu) - 1);

	CGUIIconListAbstract *pIconList = CreatePluginIconList(iIcon);
	if (pIconList)
	{
		bIconsOk = true;
		salamander->SetIconListForGUI(pIconList);
	}
	
	if (g_oTcFsPlugin.IsInitialized())
	{
		salamander->SetChangeDriveMenuItem(szFileMenu, iIcon);
	}
	salamander->SetPluginIcon(bIconsOk ? 0 : -1);
	salamander->SetPluginMenuAndToolbarIcon(iIcon);

	if (g_szInstallExtensions[0] != TEXT('\0'))
	{
		SalamanderGeneral->ToLowerCase(g_szInstallExtensions);
		
		if (g_installExtenstionType == INSTEXT_ARCHIVER)
		{
			assert(g_oTcPackPlugin.IsInitialized());
			salamander->AddPanelArchiver(g_szInstallExtensions,
				(g_oTcPackPlugin.GetPackerCaps() & PK_CAPS_MODIFY) != 0,
				TRUE);
			TCHAR szTitle[128];
			g_oTcPackPlugin.GetTitle(szTitle, COUNTOF(szTitle));
			salamander->AddCustomUnpacker(szTitle, g_szInstallExtensions, TRUE);
			if (g_oTcPackPlugin.GetPackerCaps() & PK_CAPS_NEW)
			{
				salamander->AddCustomPacker(szTitle, g_szInstallExtensions, TRUE);
			}
		}
		else if (g_installExtenstionType == INSTEXT_VIEWER)
		{
			assert(g_oTcListPlugin.IsInitialized());
			salamander->AddViewer(g_szInstallExtensions, TRUE);
		}
		else
		{
			assert(g_installExtenstionType == INSTEXT_NONE);
		}
	}
}


void WINAPI
CPluginInterface::ReleasePluginDataInterface(
	CPluginDataInterfaceAbstract *pluginData
)
{
	delete pluginData;
}


void WINAPI
CPluginInterface::ClearHistory(HWND parent)
{

}


CPluginInterfaceForArchiverAbstract * WINAPI
CPluginInterface::GetInterfaceForArchiver()
{
	return g_oTcPackPlugin.IsInitialized() ? &InterfaceForArchiver : NULL;
}


CPluginInterfaceForViewerAbstract * WINAPI
CPluginInterface::GetInterfaceForViewer()
{
	return g_oTcListPlugin.IsInitialized() ? &InterfaceForViewer : NULL;
}


CPluginInterfaceForMenuExtAbstract * WINAPI
CPluginInterface::GetInterfaceForMenuExt()
{
	return NULL;
}


CPluginInterfaceForFSAbstract * WINAPI
CPluginInterface::GetInterfaceForFS()
{
	return g_oTcFsPlugin.IsInitialized() ? &InterfaceForFS : NULL;
}


CPluginInterfaceForThumbLoaderAbstract * WINAPI
CPluginInterface::GetInterfaceForThumbLoader()
{
	return NULL;
}


void WINAPI
CPluginInterface::Event(int event, DWORD param)
{
	if (event == PLUGINEVENT_COLORSCHANGED) {
		// nutne DFSImageList != NULL, jinak by entry-point vratil chybu
		COLORREF bkColor = SalamanderGeneral->GetCurrentColor(SALCOL_ITEM_BK_NORMAL);
		if (ImageList_GetBkColor(g_himlSimpleIcons) != bkColor)
			ImageList_SetBkColor(g_himlSimpleIcons, bkColor);
	}	
}
