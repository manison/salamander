#include "precomp.h"
#include "resource.h"
#include "tcfs.h"
#include "tcpack.h"
#include "tclist.h"
#include "salplug.h"
#include "tcplug.h"
#include "globals.h"
#include "utils.h"
#include "verinfo.h"


BOOL WINAPI DllMain(
	HINSTANCE hModule,
	DWORD dwReason,
	LPVOID lpvReserved
)
{
	if (dwReason == DLL_PROCESS_ATTACH) {
		g_hInstance = hModule;
		SetLangInstance(hModule);
		DisableThreadLibraryCalls(hModule);
		_CrtSetDbgFlag(_CRTDBG_ALLOC_MEM_DF | _CRTDBG_LEAK_CHECK_DF);
	}

	return TRUE;
}


CPluginInterfaceAbstract*
WINAPI SalamanderPluginEntry(
	CSalamanderPluginEntryAbstract *salamander
)
{
	SalamanderDebug = salamander->GetSalamanderDebug();
	SalamanderVersion = salamander->GetVersion();
	
	HANDLES_CAN_USE_TRACE();
	CALL_STACK_MESSAGE1("SalamanderPluginEntry()");

	SalamanderGeneral = salamander->GetSalamanderGeneral();
	SalamanderGUI = salamander->GetSalamanderGUI();

	// compatible with 3.0b1+
	if (salamander->GetVersion() < SALSDK_COMPATIBLE_WITH_VER) {
		// reject older versions
		
		TCHAR szReject[256];

		LoadString(g_hInstance, IDS_OLDSALAMANDER, szReject, COUNTOF(szReject));
		
		SalamanderGeneral->SalMessageBox(
			salamander->GetParentWindow(),
			szReject,
			GetMsgBoxCaption(),
			MB_OK | MB_ICONERROR);
		
		return NULL;
	}

	HINSTANCE hLangInst = salamander->LoadLanguageModule(
		salamander->GetParentWindow(),
		GetPluginName());
	if (!hLangInst)
		return NULL;
	SetLangInstance(hLangInst);

	{
		TCHAR szBugMsg[256];
		LoadString(GetLangInstance(), IDS_BUGMSG, szBugMsg, COUNTOF(szBugMsg));
		SalamanderGeneral->SetPluginBugReportInfo(szBugMsg,
			TEXT("support@manison.cz"));
	}

	// set plugin home-page URL
	salamander->SetPluginHomePageURL(TEXT("www.manison.cz"));

	HRESULT hr;
	hr = InitializeTcPlug();
	if (FAILED(hr)) {
		TCHAR szErrMsg[256];
		int nIdMessage = -1;
		
		switch (hr)
		{
			case TC_E_SILENT:
				// already displayed, do nothing
				break;

			// BUG 3: "Initialization failed" message is shown if the
			//        WFX plugin is not found at all.
			case __HRESULT_FROM_WIN32(ERROR_FILE_NOT_FOUND):
				nIdMessage = IDS_TCNOTFOUND;
				break;

			case __HRESULT_FROM_WIN32(ERROR_INVALID_DATA):
			case __HRESULT_FROM_WIN32(ERROR_UNSUPPORTED_COMPRESSION):
				// something went wrong during installation
				nIdMessage = IDS_INSTALLFAIL;
				break;

			default:
				nIdMessage = IDS_INITFAIL;
				break;
		}
		
		if (nIdMessage > 0)
		{
			LoadString(GetLangInstance(), nIdMessage, szErrMsg,
				COUNTOF(szErrMsg));

			SalamanderGeneral->SalMessageBox(
				salamander->GetParentWindow(),
				szErrMsg,
				GetMsgBoxCaption(),
				MB_OK | MB_ICONERROR);
		}
		
		return NULL;
	}

	if (!InitPlugin()) {
		return NULL;
	}

	TCHAR szFSName[MAX_PATH];
	TCHAR szSuggestedFSName[MAX_PATH];

	if (g_oTcFsPlugin.IsInitialized())
	{
		hr = g_oTcFsPlugin.GetRawName(szFSName, COUNTOF(szFSName));
		if (FAILED(hr))	{
			ReleasePlugin();
			return NULL;
		}

#if 0
		hr = g_oTcFsPlugin.GetRootName(szRegName, COUNTOF(szRegName));
		if (FAILED(hr)) {
			ReleasePlugin();
			return NULL;
		}
#endif

		CreateSalFsName(szSuggestedFSName, COUNTOF(szSuggestedFSName), szFSName);
	}

	VERINFO verinfo;
	GetVerInfo(verinfo);

	UINT uFlags = 0;
	uFlags |= g_oTcFsPlugin.IsInitialized() ? FUNCTION_FILESYSTEM : 0;
	if (g_oTcPackPlugin.IsInitialized())
	{
		uFlags |= FUNCTION_PANELARCHIVERVIEW | FUNCTION_CUSTOMARCHIVERUNPACK;
		UINT uPackerCaps = g_oTcPackPlugin.GetPackerCaps();
		if (uPackerCaps & PK_CAPS_MODIFY)
		{
			uFlags |= FUNCTION_PANELARCHIVEREDIT;
		}
		if (uPackerCaps & PK_CAPS_NEW)
		{
			uFlags |= FUNCTION_CUSTOMARCHIVERPACK;
		}
	}
	uFlags |= g_oTcListPlugin.IsInitialized() ? FUNCTION_VIEWER : 0;
	assert(uFlags != 0);

	TCHAR szLocalizedName[128];
	LoadString(GetLangInstance(), IDS_LOCALIZEDNAME, szLocalizedName, COUNTOF(szLocalizedName));

	TCHAR szLocalizedDescription[256];
	LoadString(GetLangInstance(), IDS_DESCRIPTION, szLocalizedDescription, COUNTOF(szLocalizedDescription));

	TCHAR szName[128];
	LPCTSTR pszBaseName = GetPluginFileName();
	assert(pszBaseName);
	if (pszBaseName)
	{
		StringCchPrintf(szName, COUNTOF(szName), _T("%s (%.64s)"),
			szLocalizedName, pszBaseName);
	}

	uFlags |= FUNCTION_LOADSAVECONFIGURATION /*| FUNCTION_CONFIGURATION */;

	// nastavime zakladni informace o pluginu
	salamander->SetBasicPluginData(
		pszBaseName ? szName : szLocalizedName,
		uFlags,
		verinfo.szVersion,
		verinfo.szCopyright,
		szLocalizedDescription,
		TEXT("TC Proxy"),
		g_oTcPackPlugin.IsInitialized() ? TEXT("XXX") : NULL,
		g_oTcFsPlugin.IsInitialized() ? szSuggestedFSName : NULL);

	if (g_oTcFsPlugin.IsInitialized())
	{
		SalamanderGeneral->GetPluginFSName(g_szAssignedFSName, 0);
		g_cchAssignedFSName = (int)_tcslen(g_szAssignedFSName);
	}

	if (g_oTcFsPlugin.NeedsCryptCallback() ||
		g_oTcPackPlugin.NeedsCryptCallback())
	{
		SalamanderGeneral->SetPluginUsesPasswordManager();
	}

	return &PluginInterface;
}


int WINAPI SalamanderPluginGetReqVer()
{
	// Compatible with 3.0
	return SALSDK_COMPATIBLE_WITH_VER;
}


int WINAPI SalamanderPluginGetSDKVer()
{
	return LAST_VERSION_OF_SALAMANDER;
}
