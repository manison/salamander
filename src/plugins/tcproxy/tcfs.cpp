#include "precomp.h"
#include "resource.h"
#include "tcfs.h"
#include "tcplug.h"
#include "requestdlg.h"
#include "progressdlg.h"
#include "utils.h"
#include "globals.h"
#include "crypt.h"
#include "shim.h"
#include "strconv.h"

extern CShimManager g_oShimMgr;


static const char* tcfsFnNames[] = {
	// mandatory
	// (if number of mandatory fns change, don't forget to modify
	// the Load() method!)
	__PFN_NAME_W("FsInit"),
	__PFN_NAME_W("FsFindFirst"),
	__PFN_NAME_W("FsFindNext"),
	__PFN_NAME("FsFindClose"),

	// optional
	__PFN_NAME_W("FsMkDir"),
	__PFN_NAME_W("FsExecuteFile"),
	__PFN_NAME_W("FsRenMovFile"),
	__PFN_NAME_W("FsGetFile"),
	__PFN_NAME_W("FsPutFile"),
	__PFN_NAME_W("FsDeleteFile"),
	__PFN_NAME_W("FsRemoveDir"),
	__PFN_NAME_W("FsDisconnect"),
	__PFN_NAME_W("FsSetAttr"),
	__PFN_NAME_W("FsSetTime"),
	__PFN_NAME_W("FsStatusInfo"),
	__PFN_NAME_W("FsGetDefRootName"),
	__PFN_NAME_W("FsExtractCustomIcon"),
	__PFN_NAME("FsSetDefaultParams"),
	__PFN_NAME_W("FsSetCryptCallback"),
};


#if _WIN64
CTcFsPlugin::TRegisteredPluginArray CTcFsPlugin::s_oRegisteredPlugins;
#endif


CTcFsPlugin::CTcFsPlugin()
{
	m_bConnected = false;
	m_szConnectedPath[0] = TEXT('\0');
	m_pEvents = NULL;
	m_bProgressEnabled = true;
	m_bCancelled = false;
}


CTcFsPlugin::~CTcFsPlugin()
{
	assert(!m_bConnected);
#pragma warning(push)
#pragma warning(disable : 4312)
	InterlockedExchangePointer((volatile PVOID *)&m_pEvents, NULL);
#pragma warning(pop)
}


HRESULT CTcFsPlugin::Load(LPCSTR pszFileName)
{
	HRESULT hr;

	hr = LoadInternal(pszFileName, tcfsFnNames, 4);
	if (hr == S_OK) {
		
	}
	return hr;
}


static BOOL CALLBACK EnumWindowsProc(
	HWND hwnd,
	LPARAM lParam
)
{
	LONG_PTR hinstWnd;

	hinstWnd = GetWindowLongPtr(hwnd, GWLP_HINSTANCE);
	if (hinstWnd == lParam)
	{
		DestroyWindow(hwnd);
	}

	return TRUE;
}


HRESULT CTcFsPlugin::Unload()
{
	// Misbehaved plugins leaves windows after the plugin is
	// unloaded and the Salamander crashes on exit when the left window
	// is destroyed but its window procedure lies in unloaded module.
	// TODO: share this code between all plugin types

	// Delphi creates windows of the 'TPUtilClass' when AllocateHwnd
	// is called
	// Problematic plugins: Temporary Panel (TempPanel.wfx)

	HINSTANCE hInst = GetHModule();
	EnumWindows(EnumWindowsProc, (LPARAM)hInst);

	HRESULT hr = _baseClass::Unload();
	if (hr == S_OK) {
		UnregisterPlugin(this);
		CloseProgress();
	}
	return hr;
}


HRESULT CTcFsPlugin::Initialize()
{
	if (m_dll.fn.FsInit == NULL && m_dll.fnW.FsInitW == NULL)
		return E_FAIL; // not loaded

	int nPlugin = RegisterPlugin(this);

	__try
	{
		int res;
		bool bUnicode;

		bUnicode = m_dll.fn.FsInit == NULL ||
			(m_dll.fnW.FsInitW != NULL && g_oShimMgr.GetFlag(CShimManager::SHIMF_FS_FORCE_INIT_UNICODE_API));
		
		if (!bUnicode)
		{
			res = m_dll.fn.FsInit(nPlugin,
				ProgressProc, LogProc, RequestProc);
			if (res != 0 && m_dll.fnW.FsInitW != NULL)
			{
				// ANSI initialization failed but Unicode
				// initialization is available. Try that
				// and prefer Unicode APIs from now on.
				bUnicode = true;
				g_oShimMgr.PreferUnicodeApi();
			}
		}

		if (bUnicode)
		{
			res = m_dll.fnW.FsInitW(nPlugin,
				ProgressProcW, LogProcW, RequestProcW);
		}

		if (res != 0)
		{
			UnregisterPlugin(this);
			return E_FAIL;
		}

		if (m_dll.fn.FsSetCryptCallback != NULL)
		{
			m_dll.fn.FsSetCryptCallback(CryptProc, CryptGetNr(), CryptGetFlags());
		}
		else if (m_dll.fnW.FsSetCryptCallbackW != NULL)
		{
			m_dll.fnW.FsSetCryptCallbackW(CryptProcW, CryptGetNr(), CryptGetFlags());
		}

		if (m_dll.fn.FsGetDefRootName)
		{
			char szRoot[128];

			memset(szRoot, 0, sizeof(szRoot));
			m_dll.fn.FsGetDefRootName(szRoot, sizeof(szRoot));
			if (szRoot[0] != _T('\0'))
			{
				g_oShimMgr.FsInitialized(szRoot);
			}
		}
	}
	__except(TcFsExceptionHandler(GetExceptionCode()))
	{
		UnregisterPlugin(this);
		return TC_E_EXCEPTION;
	}

	return S_OK;
}


HRESULT CTcFsPlugin::GetRootName(LPTSTR pszName, size_t cchName) const
{
	// Workaround for plugins implementing FsGetDefRootName that
	// actualy does nothing (ADO Data Source)
	memset(pszName, 0, cchName);
	
	if (m_dll.fn.FsGetDefRootName)
	{
		__try
		{
			m_dll.fn.FsGetDefRootName(pszName, (int)cchName);
			if (pszName[0] != _T('\0'))
			{
				return S_OK;
			}
		}
		__except(EXCEPTION_EXECUTE_HANDLER)
		{
		}
	}

	return GetRawName(pszName, cchName);
}

HRESULT CTcFsPlugin::GetRawName(LPTSTR pszName, size_t cchName) const
{
	TCHAR szFileName[MAX_PATH];

	if (!GetModuleFileName(m_dll.hInstance, szFileName, COUNTOF(szFileName)))
		return HRESULT_FROM_WIN32(GetLastError());
	
	const char *pszNamePart = PathFindFileName(szFileName);
	if (!pszNamePart)
		pszNamePart = szFileName;
	char *pszExt = PathFindExtension(pszNamePart);
	if (pszExt)
		*pszExt = '\0';

	StringCchCopy(pszName, cchName, pszNamePart);

	return S_OK;
}


/*static*/ int __stdcall CTcFsPlugin::ProgressProcACore(
	int PluginNr,
	char* SourceName,
	char* TargetName,
	int PercentDone
)
{
	CTcFsPlugin *pPlugin = PluginFromNr(PluginNr);
	if (!pPlugin) {
		assert(0);
		return 1; // abort
	}

	return pPlugin->Progress(SourceName, TargetName, PercentDone);
}


/*static*/ int __stdcall CTcFsPlugin::ProgressProc(
	int PluginNr,
	char* SourceName,
	char* TargetName,
	int PercentDone
)
{
	DWORD dwLastError = GetLastError();
	int res = ProgressProcACore(PluginNr, SourceName, TargetName, PercentDone);
	RestoreLastError(dwLastError);
	return res;
}


/*static*/ int __stdcall CTcFsPlugin::ProgressProcW(
	int PluginNr,
	WCHAR* SourceName,
	WCHAR* TargetName,
	int PercentDone
)
{
	DWORD dwLastError = GetLastError();
	int res = ProgressProcACore(PluginNr, W2ACC(SourceName), W2ACC(TargetName), PercentDone);
	RestoreLastError(dwLastError);
	return res;
}


/*static*/ void __stdcall CTcFsPlugin::LogProcACore(
	int PluginNr,
	int MsgType,
	char* LogString
)
{
	CTcFsPlugin *pPlugin = PluginFromNr(PluginNr);
	if (!pPlugin) {
		assert(0);
		return;
	}

	return pPlugin->Log(MsgType, LogString);
}


/*static*/ void __stdcall CTcFsPlugin::LogProc(
	int PluginNr,
	int MsgType,
	char* LogString
)
{
	DWORD dwLastError = GetLastError();
	LogProcACore(PluginNr, MsgType, LogString);
	RestoreLastError(dwLastError);
}


/*static*/ void __stdcall CTcFsPlugin::LogProcW(
	int PluginNr,
	int MsgType,
	WCHAR* LogString
)
{
	DWORD dwLastError = GetLastError();
	LogProcACore(PluginNr, MsgType, W2ACC(LogString));
	RestoreLastError(dwLastError);
}


/*static*/ BOOL __stdcall CTcFsPlugin::RequestProcACore(
	int PluginNr,
	int RequestType,
	char* CustomTitle,
	char* CustomText,
	char* ReturnedText,
	int maxlen
)
{
	CTcFsPlugin *pPlugin = PluginFromNr(PluginNr);
	if (!pPlugin) {
		assert(0);
		return FALSE; // cancel button
	}

	return pPlugin->Request(RequestType, CustomTitle, CustomText,
		ReturnedText, maxlen);
}


/*static*/ BOOL __stdcall CTcFsPlugin::RequestProc(
	int PluginNr,
	int RequestType,
	char* CustomTitle,
	char* CustomText,
	char* ReturnedText,
	int maxlen
)
{
	DWORD dwLastError = GetLastError();
	BOOL res = RequestProcACore(PluginNr, RequestType, CustomTitle, CustomText, ReturnedText, maxlen);
	RestoreLastError(dwLastError);
	return res;
}


/*static*/ BOOL __stdcall CTcFsPlugin::RequestProcW(
	int PluginNr,
	int RequestType,
	WCHAR* CustomTitle,
	WCHAR* CustomText,
	WCHAR* ReturnedText,
	int maxlen
)
{
	DWORD dwLastError = GetLastError();

	BOOL res;
	W2ABuffer returnedTextBuffer(ReturnedText, maxlen);

	res = RequestProcACore(PluginNr, RequestType, W2ACC(CustomTitle),
		W2ACC(CustomText), returnedTextBuffer,
		returnedTextBuffer.GetMaxLength());

	returnedTextBuffer.WriteBack(ReturnedText, maxlen);

	RestoreLastError(dwLastError);

	return res;
}


#ifdef _WIN64

/*static*/ int CTcFsPlugin::RegisterPlugin(CTcFsPlugin *pPlugin)
{
	s_oRegisteredPlugins.Add(pPlugin);
	pPlugin->m_nPluginNr = s_oRegisteredPlugins.Count;
	return pPlugin->m_nPluginNr;
}


/*static*/ CTcFsPlugin* CTcFsPlugin::PluginFromNr(int nPlugin)
{
	// Plugin number on 64b Windows is one-based index.
	assert(nPlugin > 0);
	if (nPlugin <= 0)
	{
		return NULL;
	}

	return s_oRegisteredPlugins[nPlugin - 1];
}


/*static*/ bool CTcFsPlugin::UnregisterPlugin(CTcFsPlugin *pPlugin)
{
	s_oRegisteredPlugins[pPlugin->m_nPluginNr - 1] = NULL;
	return true;
}

#else // _WIN64

/*static*/ int CTcFsPlugin::RegisterPlugin(CTcFsPlugin *pPlugin)
{
	return reinterpret_cast<int>(pPlugin);
}


/*static*/ CTcFsPlugin* CTcFsPlugin::PluginFromNr(int nPlugin)
{
	return reinterpret_cast<CTcFsPlugin*>(nPlugin);
}


/*static*/ bool CTcFsPlugin::UnregisterPlugin(CTcFsPlugin *pPlugin)
{
	UNREFERENCED_PARAMETER(pPlugin);
	return true;
}

#endif // _WIN64


int CTcFsPlugin::Progress(char* SourceName, char* TargetName, int PercentDone)
{
	int res = 0;
	
	if (!m_bProgressEnabled)
		return 0;
	
	if (m_dlgProgress.IsNull()) {
		if (PercentDone != 0) {
			return 0;
		}

		if (PercentDone == 100) {
			// completed in first step
			// ignore
			return 0;
		} else {
			assert(0);
			m_dlgProgress.Create(GetMsgBoxParentHWND());
		}
	}

	m_dlgProgress.SetProgress(SourceName, TargetName, PercentDone);

	if (m_dlgProgress.IsCancelled()) {
		m_bCancelled = true;
		res = 1;
	} else {
		res = 0;
	}

	if (PercentDone >= 100 && m_dlgProgress.GetRemainingItems() == 0) {
		m_dlgProgress.DestroyWindow();
	}

	PumpMessages();

	return res;
}

void CTcFsPlugin::Log(int MsgType, char* LogString)
{	
	if (m_pEvents)
		m_pEvents->OnTcFsLog(MsgType, LogString);

#ifdef _DEBUG
	{
		char s[1024];
		StringCchPrintfA(s, _countof(s), "%s\r\n", LogString);
		OutputDebugStringA(s);
	}
#endif
	
	switch (MsgType) {
	case MSGTYPE_CONNECT:
		ParseConnectMessage(LogString);
		break;
	case MSGTYPE_DISCONNECT:
		ParseDisconnectMessage(LogString);
		CloseProgress();
		break;
	case MSGTYPE_DETAILS:
		ParseDetailsMessage(LogString);
		break;
	case MSGTYPE_TRANSFERCOMPLETE:
		CloseProgress();
		break;
	case MSGTYPE_CONNECTCOMPLETE:
		CloseProgress();
		break;
	case MSGTYPE_IMPORTANTERROR:
		MessageBeep(MB_ICONERROR);
		CloseProgress();
		break;
	case MSGTYPE_OPERATIONCOMPLETE:
		CloseProgress();
		break;
	default:
		assert(0);
	}	
}

BOOL CTcFsPlugin::Request(
	int RequestType,
	char* CustomTitle,
	char* CustomText,
	char* ReturnedText,
	int maxlen
)
{
	TCHAR szTitle[128];
	TCHAR szText[128];
	HWND hWndParent = GetMsgBoxParentHWND();
	INT_PTR res;
	bool bUseMsgBox = false;
	UINT uMsgBoxFlags;
	bool bPassword = false;
	bool bBrowseBtn = false;

	if (CustomTitle && *CustomTitle) {
		StringCchCopy(szTitle, COUNTOF(szTitle), CustomTitle);
	} else {
		LoadString(GetLangInstance(), IDS_DEFAULTTITLE, szTitle, COUNTOF(szTitle));
	}

	if (CustomText && *CustomText) {
		StringCchCopy(szText, COUNTOF(szText), CustomText);
	} else {
		int nId = -1;
		
		switch (RequestType) {
		case RT_UserName:
			nId = IDS_USERNAME;
			break;
		case RT_Password:
			nId = IDS_PASSWORD;
			break;
		case RT_Account:
			nId = IDS_ACCOUNT;
			break;
		case RT_UserNameFirewall:
			nId = IDS_USERNAMEFIREWALL;
			break;
		case RT_PasswordFirewall:
			nId = IDS_PASSWORDFIREWALL;
			break;
		case RT_TargetDir:
			nId = IDS_TARGETDIR;
			break;
		case RT_URL:
			nId = IDS_URL;
			break;
		}

		if (nId > 0) {
			LoadString(GetLangInstance(), nId, szText, COUNTOF(szText));
		}
	}

	switch (RequestType) {
	case RT_Other:
		break;

	case RT_UserName:
		break;

	case RT_Password:
		bPassword = true;
		break;

	case RT_Account:
		break;

	case RT_UserNameFirewall:
		break;

	case RT_PasswordFirewall:
		bPassword = true;
		break;

	case RT_TargetDir:
		bBrowseBtn = true;
		break;

	case RT_URL:
		break;
	
	case RT_MsgOK:
		bUseMsgBox = true;
		uMsgBoxFlags = MB_ICONWARNING|MB_OK;
		break;
	
	case RT_MsgYesNo:
		bUseMsgBox = true;
		uMsgBoxFlags = MB_ICONWARNING|MB_YESNO;
		break;

	case RT_MsgOKCancel:
		bUseMsgBox = true;
		uMsgBoxFlags = MB_ICONWARNING|MB_OKCANCEL;
		break;

	default:
		assert(0);
	}

	// Close the progress window the plugin may have opened.
	CloseProgress();

	if (bUseMsgBox) {
		res = DoMessageBox(hWndParent, szText, szTitle, uMsgBoxFlags);
		if (maxlen > 0)
			ReturnedText[0] = '\0';
	} else {
		CRequestDlg dlg;
		dlg.SetTitle(szTitle, COUNTOF(szTitle));
		dlg.SetPrompt(szText, COUNTOF(szText));
		dlg.SetInput(ReturnedText, maxlen);
		dlg.SetPasswordMode(bPassword);
		dlg.SetBrowseMode(bBrowseBtn);
		res = dlg.DoModal(hWndParent);
		//dlg.GetInput(ReturnedText, maxlen);
	}

	return (res == IDOK) || (res == IDYES);
}


/* static */ bool CTcFsPlugin::IsDotOrDotDot(const char *pszPath)
{
	if (pszPath[0] == '.' && (pszPath[1] == '\0' ||
		(pszPath[1] == '.' && pszPath[2] == '\0')))
	{
		return true;
	}

	return false;
}


HANDLE CTcFsPlugin::FsFindFirstProtectedAnsiCallout(const char *pszPath, WIN32_FIND_DATA_WITH_FENCE_A &ProtectedFindData)
{
	assert(m_dll.fn.FsFindFirst);
	
	STRDUP_WITH_FENCE<512>::A sPathDup(pszPath);
	
	HANDLE h = m_dll.fn.FsFindFirst(sPathDup, ProtectedFindData);
	assert(sPathDup.CheckFenceThrow());
	assert(ProtectedFindData.CheckFenceThrow());
	return h;
}


BOOL CTcFsPlugin::FsFindNextProtectedAnsiCallout(HANDLE hFind, WIN32_FIND_DATA_WITH_FENCE_A &ProtectedFindData)
{
	assert(m_dll.fn.FsFindNext);
	BOOL b = m_dll.fn.FsFindNext(hFind, ProtectedFindData);
	assert(ProtectedFindData.CheckFenceThrow());
	return b;
}


HANDLE CTcFsPlugin::FsFindFirstProtectedUnicodeCallout(const WCHAR *pszPath, WIN32_FIND_DATA_WITH_FENCE_W &ProtectedFindData)
{
	assert(m_dll.fnW.FsFindFirstW);

	STRDUP_WITH_FENCE<2048>::W sPathDup(pszPath);

	HANDLE h = m_dll.fnW.FsFindFirstW(sPathDup, ProtectedFindData);
	assert(sPathDup.CheckFenceThrow());
	assert(ProtectedFindData.CheckFenceThrow());
	return h;
}


BOOL CTcFsPlugin::FsFindNextProtectedUnicodeCallout(HANDLE hFind, WIN32_FIND_DATA_WITH_FENCE_W &ProtectedFindData)
{
	assert(m_dll.fnW.FsFindNextW);
	BOOL b = m_dll.fnW.FsFindNextW(hFind, ProtectedFindData);
	assert(ProtectedFindData.CheckFenceThrow());
	return b;
}


HANDLE CTcFsPlugin::FsFindFirstProtectedUnicodeCalloutWithAnsiConversion(const char *pszPath, WIN32_FIND_DATA_WITH_FENCE_A &ProtectedFindData)
{
	WIN32_FIND_DATA_WITH_FENCE_W ProtectedFindDataW;
	HANDLE h = FsFindFirstProtectedUnicodeCallout(A2W(pszPath), ProtectedFindDataW);
	if (h != INVALID_HANDLE_VALUE)
	{
		ConvertWin32FindDataWToA(ProtectedFindDataW, ProtectedFindData);
	}
	return h;
}


BOOL CTcFsPlugin::FsFindNextProtectedUnicodeCalloutWithAnsiConversion(HANDLE hFind, WIN32_FIND_DATA_WITH_FENCE_A &ProtectedFindData)
{
	WIN32_FIND_DATA_WITH_FENCE_W ProtectedFindDataW;
	ConvertWin32FindDataAToW(ProtectedFindData, ProtectedFindDataW);
	BOOL b = FsFindNextProtectedUnicodeCallout(hFind, ProtectedFindDataW);
	if (b)
	{
		ConvertWin32FindDataWToA(ProtectedFindDataW, ProtectedFindData);
	}
	return b;
}


void CTcFsPlugin::ConvertWin32FindDataWToA(const WIN32_FIND_DATAW &src, WIN32_FIND_DATAA &dst)
{
	// Zkopiruj vsechny polozky od zacatku struktury az do cFileName.
	memcpy(&dst, &src, offsetof(WIN32_FIND_DATA, cFileName));

	size_t len;
	if (FAILED(StringCchLengthW(src.cFileName, COUNTOF(src.cFileName) - 1, &len)))
	{
		len = COUNTOF(src.cFileName) - 1;
	}

	if (len == 0)
	{
		dst.cFileName[0] = '\0';
	}
	else
	{
		int cch = WideCharToMultiByte(
			CP_ACP,
			WC_NO_BEST_FIT_CHARS,
			src.cFileName,
			(int)len,
			dst.cFileName,
			sizeof(dst.cFileName) - 1,
			NULL,
			NULL);
		if (cch > 0)
		{
			dst.cFileName[cch] = '\0';
		}
	}

	dst.cAlternateFileName[0] = '\0';
}


void CTcFsPlugin::ConvertWin32FindDataAToW(const WIN32_FIND_DATAA &src, WIN32_FIND_DATAW &dst)
{
	// Zkopiruj vsechny polozky od zacatku struktury az do cFileName.
	memcpy(&dst, &src, offsetof(WIN32_FIND_DATA, cFileName));

	size_t len;
	if (FAILED(StringCchLengthA(src.cFileName, COUNTOF(src.cFileName) - 1, &len)))
	{
		len = COUNTOF(src.cFileName) - 1;
	}

	if (len == 0)
	{
		dst.cFileName[0] = L'\0';
	}
	else
	{
		int cch = MultiByteToWideChar(
			CP_ACP,
			0,
			src.cFileName,
			(int)len,
			dst.cFileName,
			sizeof(dst.cFileName));
		if (cch > 0)
		{
			dst.cFileName[cch] = L'\0';
		}
	}

	dst.cAlternateFileName[0] = L'\0';
}


HANDLE CTcFsPlugin::FsFindFirstProtected(const char *pszPath, WIN32_FIND_DATA_WITH_FENCE &ProtectedFindData)
{
	bool bUnicode;
	HANDLE hFind;
	
	bUnicode = m_dll.fn.FsFindFirst == NULL ||
		(m_dll.fnW.FsFindFirstW != NULL && g_oShimMgr.GetFlag(CShimManager::SHIMF_FS_FORCE_ENUMERATION_UNICODE_API));

	if (bUnicode)
	{
		hFind = FsFindFirstProtectedUnicodeCalloutWithAnsiConversion(pszPath, ProtectedFindData);
	}
	else
	{
		hFind = FsFindFirstProtectedAnsiCallout(pszPath, ProtectedFindData);
	}

	return hFind;
}


BOOL CTcFsPlugin::FsFindNextProtected(HANDLE hFind, WIN32_FIND_DATA_WITH_FENCE &ProtectedFindData)
{
	bool bUnicode;
	BOOL ret;

	bUnicode = m_dll.fn.FsFindNext == NULL ||
		(m_dll.fnW.FsFindNextW != NULL && g_oShimMgr.GetFlag(CShimManager::SHIMF_FS_FORCE_ENUMERATION_UNICODE_API));

	if (bUnicode)
	{
		ret = FsFindNextProtectedUnicodeCalloutWithAnsiConversion(hFind, ProtectedFindData);
	}
	else
	{
		ret = FsFindNextProtectedAnsiCallout(hFind, ProtectedFindData);
	}

	return ret;
}


HRESULT CTcFsPlugin::FindFirst(
	HANDLE *phFind,
	const char *pszPath,
	WIN32_FIND_DATA *pFindData
)
{
	assert(m_dll.fn.FsFindFirst || m_dll.fnW.FsFindFirstW);
	if (m_dll.fn.FsFindFirst == NULL && m_dll.fnW.FsFindFirstW == NULL)
	{
		// not loaded
		*phFind = INVALID_HANDLE_VALUE;
		return HRESULT_FROM_WIN32(ERROR_INVALID_FUNCTION);
	}

	__try
	{
		WIN32_FIND_DATA_WITH_FENCE ProtectedFindData(pFindData);
		
		*phFind = FsFindFirstProtected(pszPath, ProtectedFindData);
		if (*phFind != INVALID_HANDLE_VALUE)
		{
			// eliminate . and .. entries that some stupid plugins (RAM Copy) pass
			while (IsDotOrDotDot(ProtectedFindData.FindData.cFileName))
			{
				if (!FsFindNextProtected(*phFind, ProtectedFindData))
				{
					// the path definitely exists but there are no
					// files except the . or .. entries
					m_dll.fn.FsFindClose(*phFind);
					*phFind = INVALID_HANDLE_VALUE;
					return HRESULT_FROM_WIN32(ERROR_NO_MORE_FILES);
				}
			}
			
			*pFindData = ProtectedFindData;
			return S_OK;
		}
	}
	__except(TcFsExceptionHandler(GetExceptionCode()))
	{
		m_bConnected = false;
		return TC_E_EXCEPTION;
	}

	// FIXME
	// If the plugin fails to list the directory, treat it
	// as disconnected
	// (workaround for the WebDAV plugin)
	// This causes problems with other plugins, though (sftp for example).
	// Disabled for now, until better aproach will be discovered.
#if 0
	m_bConnected = false;
#endif
	
	// Some plugins fail with INVALID_HANDLE_VALUE but
	// don't set the last error.
	DWORD err = GetLastError();
	return (err == NO_ERROR) ? E_FAIL : HRESULT_FROM_WIN32(err);
}


HRESULT CTcFsPlugin::FindNext(HANDLE hFind, WIN32_FIND_DATA *pFindData)
{
	assert(m_dll.fn.FsFindNext || m_dll.fnW.FsFindNextW);
	if (m_dll.fn.FsFindNext == NULL && m_dll.fnW.FsFindNextW == NULL)
	{
		// not loaded
		return HRESULT_FROM_WIN32(ERROR_INVALID_FUNCTION);
	}

	__try
	{
		// Initialize ProtectedFindData with copy of the find data from
		// previous passes, since some plugins rely on data that they set
		// previously. (The sample plugin that comes with the SDK only
		// initializes attributes and time fields in the FindFirst.)
		WIN32_FIND_DATA_WITH_FENCE ProtectedFindData(pFindData);
		
		if (!FsFindNextProtected(hFind, ProtectedFindData)) {
			return HRESULT_FROM_WIN32(ERROR_NO_MORE_FILES);
		}

		// eliminate . and .. entries that some stupid plugins (RAM Copy) pass
		while (IsDotOrDotDot(ProtectedFindData.FindData.cFileName))
		{
			if (!FsFindNextProtected(hFind, ProtectedFindData))
			{
				return HRESULT_FROM_WIN32(ERROR_NO_MORE_FILES);
			}
		}

		*pFindData = ProtectedFindData;

	}
	__except(TcFsExceptionHandler(GetExceptionCode()))
	{
		return TC_E_EXCEPTION;
	}

	return S_OK;
}


HRESULT CTcFsPlugin::FindClose(HANDLE hFind)
{
	HRESULT hr;
	
	assert(m_dll.fn.FsFindClose);
	if (!m_dll.fn.FsFindClose) {
		// not loaded
		return HRESULT_FROM_WIN32(ERROR_INVALID_FUNCTION);
	}

	__try
	{
		hr = (m_dll.fn.FsFindClose(hFind) == 0) ? S_OK : E_FAIL;
	}
	__except(TcFsExceptionHandler(GetExceptionCode()))
	{
		hr = TC_E_EXCEPTION;
	}
	
	return hr;
}


int CTcFsPlugin::FsExecuteFileProtectedAnsiCallout(
	HWND hWndParent,
	char *pszRemoteName,
	const char *pszVerb
)
{
	assert(m_dll.fn.FsExecuteFile);

	STRDUP_WITH_FENCE<128>::A sVerbDup(pszVerb);
	int res = m_dll.fn.FsExecuteFile(hWndParent, pszRemoteName, sVerbDup);
	assert(sVerbDup.CheckFenceThrow());
	return res;
}


int CTcFsPlugin::FsExecuteFileProtectedUnicodeCallout(
	HWND hWndParent,
	WCHAR *pszRemoteName,
	const WCHAR *pszVerb
	)
{
	assert(m_dll.fnW.FsExecuteFileW);

	STRDUP_WITH_FENCE<128>::W sVerbDup(pszVerb);
	int res = m_dll.fnW.FsExecuteFileW(hWndParent, pszRemoteName, sVerbDup);
	assert(sVerbDup.CheckFenceThrow());
	return res;
}


int CTcFsPlugin::FsExecuteFileProtectedUnicodeCalloutWithAnsiConversion(
	HWND hWndParent,
	char *pszRemoteName,
	const char *pszVerb
)
{
	int res;
	A2WBuffer remoteNameBuffer(pszRemoteName, MAX_PATH);

	res = FsExecuteFileProtectedUnicodeCallout(hWndParent, remoteNameBuffer, A2W(pszVerb));

	remoteNameBuffer.WriteBack(pszRemoteName, MAX_PATH);

	return res;
}


int CTcFsPlugin::FsExecuteFileProtected(
	HWND hWndParent,
	char *pszRemoteName,
	const char *pszVerb
)
{
	assert(m_dll.fn.FsExecuteFile || m_dll.fnW.FsExecuteFileW);

	int res;
	bool bUnicode;

	bUnicode = m_dll.fn.FsExecuteFile == NULL ||
		(m_dll.fnW.FsExecuteFileW != NULL && g_oShimMgr.GetFlag(CShimManager::SHIMF_FS_FORCE_EXEC_UNICODE_API));

	if (bUnicode)
	{
		res = FsExecuteFileProtectedUnicodeCalloutWithAnsiConversion(hWndParent, pszRemoteName, pszVerb);
	}
	else
	{
		res = FsExecuteFileProtectedAnsiCallout(hWndParent, pszRemoteName, pszVerb);
	}

	return res;
}


HRESULT CTcFsPlugin::ExecuteFile(
	HWND hWndParent,
	char *pszPath,
	const char *pszVerb
)
{
	HRESULT hr;
	
	if (!m_dll.hInstance)
		return HRESULT_FROM_WIN32(ERROR_INVALID_FUNCTION);
	if (m_dll.fn.FsExecuteFile == NULL && m_dll.fnW.FsExecuteFileW == NULL)
		return HRESULT_FROM_WIN32(ERROR_CALL_NOT_IMPLEMENTED);

	int res;
	
	__try
	{
		res = FsExecuteFileProtected(hWndParent, pszPath, pszVerb);

		switch (res) {
		case FS_EXEC_OK:
			hr = S_OK;
			break;
		case FS_EXEC_ERROR:
			hr = E_FAIL;
			break;
		case FS_EXEC_SYMLINK:
			hr = TC_S_EXEC_SYMLINK;
			break;
		case FS_EXEC_YOURSELF:
			hr = TC_S_EXEC_YOURSELF;
			break;
		default:
			assert(0);
			hr = E_FAIL;
			break;
		}
	}
	__except(TcFsExceptionHandler(GetExceptionCode()))
	{
		hr = TC_E_EXCEPTION;
	}

	return hr;
}


int CTcFsPlugin::FsGetFileProtected(
	LPCTSTR pszRemoteName,
	LPCTSTR pszLocalName,
	UINT uFlags,
	RemoteInfoStruct *pRI
)
{
	assert(m_dll.fn.FsGetFile || m_dll.fnW.FsGetFileW);

	int res;
	bool bUnicode;
	
	bUnicode = m_dll.fn.FsGetFile == NULL ||
		(m_dll.fnW.FsGetFileW != NULL && g_oShimMgr.GetFlag(CShimManager::SHIMF_FS_FORCE_GETFILE_UNICODE_API));


	if (bUnicode)
	{
		res = FsGetFileProtectedUnicodeCalloutWithAnsiConversion(pszRemoteName, pszLocalName, uFlags, pRI);
	}
	else
	{
		res = FsGetFileProtectedAnsiCallout(pszRemoteName, pszLocalName, uFlags, pRI);
	}

	return res;
}


int CTcFsPlugin::FsGetFileProtectedAnsiCallout(
	LPCSTR pszRemoteName,
	LPCSTR pszLocalName,
	UINT uFlags,
	RemoteInfoStruct *pRI
)
{
	assert(m_dll.fn.FsGetFile);
	STRDUP_WITH_FENCE<512>::A sRemoteNameDup(pszRemoteName);
	STRDUP_WITH_FENCE<512>::A sLocalNameDup(pszLocalName);
	int res = m_dll.fn.FsGetFile(sRemoteNameDup, sLocalNameDup, uFlags, pRI);
	assert(sRemoteNameDup.CheckFenceThrow());
	assert(sLocalNameDup.CheckFenceThrow());
	return res;
}


int CTcFsPlugin::FsGetFileProtectedUnicodeCallout(
	LPCWSTR pszRemoteName,
	LPCWSTR pszLocalName,
	UINT uFlags,
	RemoteInfoStruct *pRI
)
{
	assert(m_dll.fnW.FsGetFileW);
	STRDUP_WITH_FENCE<512>::W sRemoteNameDup(pszRemoteName);
	STRDUP_WITH_FENCE<512>::W sLocalNameDup(pszLocalName);
	int res = m_dll.fnW.FsGetFileW(sRemoteNameDup, sLocalNameDup, uFlags, pRI);
	assert(sRemoteNameDup.CheckFenceThrow());
	assert(sLocalNameDup.CheckFenceThrow());
	return res;
}


int CTcFsPlugin::FsGetFileProtectedUnicodeCalloutWithAnsiConversion(
	LPCSTR pszRemoteName,
	LPCSTR pszLocalName,
	UINT uFlags,
	RemoteInfoStruct *pRI
)
{
	return FsGetFileProtectedUnicodeCallout(A2W(pszRemoteName), A2W(pszLocalName), uFlags, pRI);
}


HRESULT CTcFsPlugin::GetFile(
	LPCTSTR pszRemoteName,
	LPCTSTR pszLocalName,
	UINT uFlags,
	RemoteInfoStruct *pRI
)
{
	if (!m_dll.hInstance)
		return HRESULT_FROM_WIN32(ERROR_INVALID_FUNCTION);
	if (m_dll.fn.FsGetFile == NULL && m_dll.fnW.FsGetFileW == NULL)
		return HRESULT_FROM_WIN32(ERROR_CALL_NOT_IMPLEMENTED);

	HRESULT hr;

	__try
	{
		int res = FsGetFileProtected(
			pszRemoteName,
			pszLocalName,
			uFlags, pRI);

		switch (res) {
		case FS_FILE_OK:
			hr = S_OK;
			break;
		case FS_FILE_EXISTS:
			hr = HRESULT_FROM_WIN32(ERROR_FILE_EXISTS);
			break;
		case FS_FILE_NOTFOUND:
			hr = HRESULT_FROM_WIN32(ERROR_FILE_NOT_FOUND);
			break;
		case FS_FILE_READERROR:
			hr = TC_E_READERROR;
			break;
		case FS_FILE_WRITEERROR:
			hr = TC_E_WRITEERROR;
			break;
		case FS_FILE_USERABORT:
			hr = HRESULT_FROM_WIN32(ERROR_CANCELLED);
			break;
		case FS_FILE_NOTSUPPORTED:
			hr = HRESULT_FROM_WIN32(TC_E_UNSUPPORTED);
			break;
		case FS_FILE_EXISTSRESUMEALLOWED:
			hr = TC_E_RESUMEALLOWED;
			break;
		default:
			assert(0);
			hr = E_FAIL;
			break;
		}
	}
	__except(TcFsExceptionHandler(GetExceptionCode()))
	{
		hr = TC_E_EXCEPTION;
	}

	return hr;
}


int CTcFsPlugin::FsPutFileProtected(
	LPCTSTR pszLocalName,
	LPCTSTR pszRemoteName,
	UINT uFlags
)
{
	assert(m_dll.fn.FsPutFile || m_dll.fnW.FsPutFileW);

	int res;
	bool bUnicode;
	
	bUnicode = m_dll.fn.FsPutFile == NULL ||
		(m_dll.fnW.FsPutFileW != NULL && g_oShimMgr.GetFlag(CShimManager::SHIMF_FS_FORCE_PUTFILE_UNICODE_API));

	if (bUnicode)
	{
		res = FsPutFileProtectedUnicodeCalloutWithAnsiConversion(pszLocalName, pszRemoteName, uFlags);
	}
	else
	{
		res = FsPutFileProtectedAnsiCallout(pszLocalName, pszRemoteName, uFlags);
	}

	return res;
}


int CTcFsPlugin::FsPutFileProtectedAnsiCallout(
	LPCSTR pszLocalName,
	LPCSTR pszRemoteName,
	UINT uFlags
)
{
	assert(m_dll.fn.FsPutFile);
	STRDUP_WITH_FENCE<512>::A sLocalNameDup(pszLocalName);
	STRDUP_WITH_FENCE<512>::A sRemoteNameDup(pszRemoteName);
	int res = m_dll.fn.FsPutFile(sLocalNameDup, sRemoteNameDup, uFlags);
	assert(sLocalNameDup.CheckFenceThrow());
	assert(sRemoteNameDup.CheckFenceThrow());
	return res;
}


int CTcFsPlugin::FsPutFileProtectedUnicodeCallout(
	LPCWSTR pszLocalName,
	LPCWSTR pszRemoteName,
	UINT uFlags
)
{
	assert(m_dll.fnW.FsPutFileW);
	STRDUP_WITH_FENCE<512>::W sLocalNameDup(pszLocalName);
	STRDUP_WITH_FENCE<512>::W sRemoteNameDup(pszRemoteName);
	int res = m_dll.fnW.FsPutFileW(sLocalNameDup, sRemoteNameDup, uFlags);
	assert(sLocalNameDup.CheckFenceThrow());
	assert(sRemoteNameDup.CheckFenceThrow());
	return res;
}


int CTcFsPlugin::FsPutFileProtectedUnicodeCalloutWithAnsiConversion(
	LPCSTR pszLocalName,
	LPCSTR pszRemoteName,
	UINT uFlags
)
{
	return FsPutFileProtectedUnicodeCallout(A2W(pszLocalName), A2W(pszRemoteName), uFlags);
}


HRESULT CTcFsPlugin::PutFile(
	LPCTSTR pszLocalName,
	LPCTSTR pszRemoteName,
	UINT uFlags
)
{
	if (!m_dll.hInstance)
		return HRESULT_FROM_WIN32(ERROR_INVALID_FUNCTION);
	if (m_dll.fn.FsPutFile == NULL && m_dll.fnW.FsPutFileW == NULL)
		return HRESULT_FROM_WIN32(ERROR_CALL_NOT_IMPLEMENTED);

	HRESULT hr;
	
	__try
	{
		int res = FsPutFileProtected(pszLocalName, pszRemoteName, uFlags);

		switch (res) {
		case FS_FILE_OK:
			hr = S_OK;
			break;
		case FS_FILE_EXISTS:
			hr = HRESULT_FROM_WIN32(ERROR_FILE_EXISTS);
			break;
		case FS_FILE_NOTFOUND:
			hr = HRESULT_FROM_WIN32(ERROR_FILE_NOT_FOUND);
			break;
		case FS_FILE_READERROR:
			hr = TC_E_READERROR;
			break;
		case FS_FILE_WRITEERROR:
			hr = TC_E_WRITEERROR;
			break;
		case FS_FILE_USERABORT:
			hr = HRESULT_FROM_WIN32(ERROR_CANCELLED);
			break;
		case FS_FILE_NOTSUPPORTED:
			hr = HRESULT_FROM_WIN32(TC_E_UNSUPPORTED);
			break;
		case FS_FILE_EXISTSRESUMEALLOWED:
			hr = TC_E_RESUMEALLOWED;
			break;
		default:
			assert(0);
			hr = E_FAIL;
			break;
		}
	}
	__except(TcFsExceptionHandler(GetExceptionCode()))
	{
		hr = TC_E_EXCEPTION;
	}

	return hr;
}


int CTcFsPlugin::FsExtractCustomIconProtected(
	LPTSTR pszPath,
	UINT uFlags,
	HICON *phIcon
)
{
	assert(m_dll.fn.FsExtractCustomIcon || m_dll.fnW.FsExtractCustomIconW);

	int res;
	bool bUnicode = m_dll.fn.FsExtractCustomIcon == NULL ||
		(m_dll.fnW.FsExtractCustomIconW != NULL && g_oShimMgr.GetFlag(CShimManager::SHIMF_FS_FORCE_EXTRACTICON_UNICODE_API));

	if (bUnicode)
	{
		res = FsExtractCustomIconProtectedUnicodeCalloutWithAnsiConversion(pszPath, uFlags, phIcon);
	}
	else
	{
		res = FsExtractCustomIconProtectedAnsiCallout(pszPath, uFlags, phIcon);
	}

	return res;
}


int CTcFsPlugin::FsExtractCustomIconProtectedAnsiCallout(
	LPSTR pszPath,
	UINT uFlags,
	HICON *phIcon
)
{
	assert(m_dll.fn.FsExtractCustomIcon);
	STRDUP_WITH_FENCE<MAX_PATH>::A sPathDup(pszPath);
	int res = m_dll.fn.FsExtractCustomIcon(sPathDup, uFlags, phIcon);
	assert(sPathDup.CheckFenceThrow());
	memcpy(pszPath, sPathDup.StringData, MAX_PATH * sizeof(CHAR));
	return res;
}


int CTcFsPlugin::FsExtractCustomIconProtectedUnicodeCallout(
	LPWSTR pszPath,
	UINT uFlags,
	HICON *phIcon
)
{
	assert(m_dll.fnW.FsExtractCustomIconW);
	STRDUP_WITH_FENCE<MAX_PATH>::W sPathDup(pszPath);
	int res = m_dll.fnW.FsExtractCustomIconW(sPathDup, uFlags, phIcon);
	assert(sPathDup.CheckFenceThrow());
	memcpy(pszPath, sPathDup.StringData, MAX_PATH * sizeof(WCHAR));
	return res;
}


int CTcFsPlugin::FsExtractCustomIconProtectedUnicodeCalloutWithAnsiConversion(
	LPSTR pszPath,
	UINT uFlags,
	HICON *phIcon
)
{
	A2WBuffer buffer(pszPath, MAX_PATH);
	int res;

	res = FsExtractCustomIconProtectedUnicodeCallout(buffer, uFlags, phIcon);
	buffer.WriteBack(pszPath, MAX_PATH);

	return res;
}


HRESULT CTcFsPlugin::ExtractCustomIcon(
	LPTSTR pszPath,
	UINT uFlags,
	HICON *phIcon
)
{
	// TODO: protect with CS
	
	if (!m_dll.hInstance)
		return HRESULT_FROM_WIN32(ERROR_INVALID_FUNCTION);
	if (!m_dll.fn.FsExtractCustomIcon && !m_dll.fnW.FsExtractCustomIconW)
		return HRESULT_FROM_WIN32(ERROR_CALL_NOT_IMPLEMENTED);

	HRESULT hr;
	
	__try
	{
		int res;

		res = FsExtractCustomIconProtected(pszPath, uFlags, phIcon);

		switch (res)
		{
		case FS_ICON_EXTRACTED_DESTROY:
			hr = S_OK;
			break;
		case FS_ICON_EXTRACTED:
			hr = TC_S_ICONODESTROY;
			break;
		case FS_ICON_USEDEFAULT:
			hr = TC_E_USEDEFAULTICO;
			break;
		case FS_ICON_DELAYED:
			hr = TC_E_EXTRACTICODELAYED;
			break;
		default:
			assert(0);
			hr = E_FAIL;
			break;
		}
	}
	__except(TcFsExceptionHandler(GetExceptionCode()))
	{
		hr = TC_E_EXCEPTION;
	}

	return hr;
}


HRESULT CTcFsPlugin::SetDefaultParams(FsDefaultParamStruct* dps)
{
	if (!m_dll.hInstance)
		return HRESULT_FROM_WIN32(ERROR_INVALID_FUNCTION);
	if (!m_dll.fn.FsSetDefaultParams)
		return HRESULT_FROM_WIN32(ERROR_CALL_NOT_IMPLEMENTED);

	__try
	{
		m_dll.fn.FsSetDefaultParams(dps);
	}
	__except(TcFsExceptionHandler(GetExceptionCode()))
	{
		return TC_E_EXCEPTION;
	}

	return S_OK;
}

HRESULT CTcFsPlugin::SetDefaultParams()
{
	FsDefaultParamStruct dps;

	if (!m_dll.hInstance)
		return HRESULT_FROM_WIN32(ERROR_INVALID_FUNCTION);
	if (!m_dll.fn.FsSetDefaultParams)
		return HRESULT_FROM_WIN32(ERROR_CALL_NOT_IMPLEMENTED);

	memset(&dps, 0, sizeof(FsDefaultParamStruct));

	dps.size = sizeof(FsDefaultParamStruct);
	dps.PluginInterfaceVersionHi = 1;   // interface version
	dps.PluginInterfaceVersionLow =	30; // 1.3
	
	GetDefaultIniFile(dps.DefaultIniName, COUNTOF(dps.DefaultIniName));

	return SetDefaultParams(&dps);
}


void CTcFsPlugin::FsStatusInfoProtected(
	LPCTSTR pszPath,
	UINT uStatus,
	UINT uOperation
)
{
	assert(m_dll.fn.FsStatusInfo || m_dll.fnW.FsStatusInfoW);

	bool bUnicode;
	
	bUnicode = m_dll.fn.FsStatusInfo == NULL ||
		(m_dll.fnW.FsStatusInfoW != NULL && g_oShimMgr.GetFlag(CShimManager::SHIMF_FS_FORCE_STATUSINFO_UNICODE_API));

	if (bUnicode)
	{
		FsStatusInfoProtectedUnicodeCalloutWithAnsiConversion(pszPath, uStatus, uOperation);
	}
	else
	{
		FsStatusInfoProtectedAnsiCallout(pszPath, uStatus, uOperation);
	}
}


void CTcFsPlugin::FsStatusInfoProtectedAnsiCallout(
	LPCSTR pszPath,
	UINT uStatus,
	UINT uOperation
)
{
	assert(m_dll.fn.FsStatusInfo);
	STRDUP_WITH_FENCE<512>::A sPathDup(pszPath);
	m_dll.fn.FsStatusInfo(sPathDup, uStatus, uOperation);
	assert(sPathDup.CheckFenceThrow());
}


void CTcFsPlugin::FsStatusInfoProtectedUnicodeCallout(
	LPCWSTR pszPath,
	UINT uStatus,
	UINT uOperation
)
{
	assert(m_dll.fnW.FsStatusInfoW);
	STRDUP_WITH_FENCE<512>::W sPathDup(pszPath);
	m_dll.fnW.FsStatusInfoW(sPathDup, uStatus, uOperation);
	assert(sPathDup.CheckFenceThrow());
}


void CTcFsPlugin::FsStatusInfoProtectedUnicodeCalloutWithAnsiConversion(
	LPCSTR pszPath,
	UINT uStatus,
	UINT uOperation
)
{
	FsStatusInfoProtectedUnicodeCallout(A2W(pszPath), uStatus, uOperation);
}


HRESULT CTcFsPlugin::StatusInfo(
	LPCTSTR pszPath,
	UINT uStatus,
	UINT uOperation
)
{
	if (!m_dll.hInstance)
		return HRESULT_FROM_WIN32(ERROR_INVALID_FUNCTION);
	if (m_dll.fn.FsStatusInfo == NULL && m_dll.fnW.FsStatusInfoW == NULL)
		return HRESULT_FROM_WIN32(ERROR_CALL_NOT_IMPLEMENTED);

	__try
	{
		FsStatusInfoProtected(pszPath, uStatus, uOperation);
	}
	__except(TcFsExceptionHandler(GetExceptionCode()))
	{
		return TC_E_EXCEPTION;
	}

	return S_OK;
}


HRESULT CTcFsPlugin::CloseProgress()
{
	if (!m_dlgProgress.IsNull()) {
		m_dlgProgress.DestroyWindow();
		return S_OK;
	}

	return S_FALSE;
}


void CTcFsPlugin::PopupProgress(UINT cTotal, bool bForce)
{
	assert(m_bProgressEnabled);
	if (!m_bProgressEnabled)
		return;
	
	assert(m_dlgProgress.IsNull() || bForce);
	if (m_dlgProgress.IsNull())
	{
		m_dlgProgress.Create(GetMsgBoxParentHWND());
	}
	else if (!bForce)
	{
		return;
	}

	m_dlgProgress.SetTotalItems(cTotal);

	PumpMessages();
}


void CTcFsPlugin::AdvanceTotalProgress(UINT iTotal, LPCTSTR pszSrc, LPCTSTR pszDst)
{
	assert(!m_dlgProgress.IsNull());
	if (!m_dlgProgress.IsNull())
	{
		m_dlgProgress.SetTotalProgress(pszSrc, pszDst, iTotal);
	}
	
	PumpMessages();
}


int CTcFsPlugin::FsDisconnectProtected(LPCTSTR pszPath)
{
	assert(m_dll.fn.FsDisconnect);
	STRDUP_WITH_FENCE<512>::T sPathDup(pszPath);
	int res = m_dll.fn.FsDisconnect(sPathDup);
	assert(sPathDup.CheckFenceThrow());
	return res;
}


HRESULT CTcFsPlugin::Disconnect(LPCTSTR pszPath)
{	
	if (!m_dll.hInstance)
		return HRESULT_FROM_WIN32(ERROR_INVALID_FUNCTION);
	if (!m_dll.fn.FsDisconnect)
		return HRESULT_FROM_WIN32(ERROR_CALL_NOT_IMPLEMENTED);

	HRESULT hr;

	__try
	{
		if (FsDisconnectProtected(pszPath))
			hr = S_OK;
		else
			hr = E_FAIL;
	}
	__except(TcFsExceptionHandler(GetExceptionCode()))
	{
		hr = TC_E_EXCEPTION;
	}

	return hr;
}


bool CTcFsPlugin::ParseConnectMessage(LPCTSTR pszMessage)
{
	assert(!m_bConnected);
	
	size_t len = _tcslen(pszMessage);
	if (len < 8)
		return false;

	if (_tcsnicmp(pszMessage, TEXT("CONNECT"), 7) != 0)
		return false;

	LPCTSTR pszPath = pszMessage + 7;
	while (*pszPath && isspace(*pszPath))
		++pszPath;

	StringCchCopy(m_szConnectedPath, COUNTOF(m_szConnectedPath), pszPath);
	
	m_bConnected = true;

	if (m_pEvents)
		m_pEvents->OnTcFsConnect(pszPath);
	
	return true;
}


bool CTcFsPlugin::ParseDisconnectMessage(LPCTSTR pszMessage)
{
	assert(m_bConnected);
	if (m_pEvents)
		m_pEvents->OnTcFsDisconnect();
	m_bConnected = false;
	return true;
}


bool CTcFsPlugin::ParseDetailsMessage(LPCTSTR pszMessage)
{
	if (m_pEvents)
		m_pEvents->OnTcFsDetails(pszMessage);
	return true;
}


BOOL CTcFsPlugin::FsMkDirProtected(LPCTSTR pszNewDir)
{
	assert(m_dll.fn.FsMkDir || m_dll.fnW.FsMkDirW);

	BOOL res;
	bool bUnicode = m_dll.fn.FsMkDir == NULL ||
		(m_dll.fnW.FsMkDirW != NULL && g_oShimMgr.GetFlag(CShimManager::SHIMF_FS_FORCE_MKDIR_UNICODE_API));

	if (bUnicode)
	{
		res = FsMkDirProtectedUnicodeCalloutWithAnsiConversion(pszNewDir);
	}
	else
	{
		res = FsMkDirProtectedAnsiCallout(pszNewDir);
	}

	return res;
}


BOOL CTcFsPlugin::FsMkDirProtectedAnsiCallout(LPCSTR pszNewDir)
{
	assert(m_dll.fn.FsMkDir);
	STRDUP_WITH_FENCE<512>::A sNewDirDup(pszNewDir);
	BOOL res = m_dll.fn.FsMkDir(sNewDirDup);
	assert(sNewDirDup.CheckFenceThrow());
	return res;
}


BOOL CTcFsPlugin::FsMkDirProtectedUnicodeCallout(LPCWSTR pszNewDir)
{
	assert(m_dll.fnW.FsMkDirW);
	STRDUP_WITH_FENCE<512>::W sNewDirDup(pszNewDir);
	BOOL res = m_dll.fnW.FsMkDirW(sNewDirDup);
	assert(sNewDirDup.CheckFenceThrow());
	return res;
}


BOOL CTcFsPlugin::FsMkDirProtectedUnicodeCalloutWithAnsiConversion(LPCSTR pszNewDir)
{
	return FsMkDirProtectedUnicodeCallout(A2W(pszNewDir));
}


HRESULT CTcFsPlugin::MkDir(LPCTSTR pszNewDir)
{
	if (!m_dll.hInstance)
		return HRESULT_FROM_WIN32(ERROR_INVALID_FUNCTION);
	if (m_dll.fn.FsMkDir == NULL && m_dll.fnW.FsMkDirW == NULL)
		return HRESULT_FROM_WIN32(ERROR_CALL_NOT_IMPLEMENTED);

	HRESULT hr;

	__try
	{
		BOOL res = FsMkDirProtected(pszNewDir);
		if (res)
		{
			hr = S_OK;
		}
		else
		{
			//DWORD err = GetLastError();
			hr = TC_E_MKDIRFAIL;
		}
	}
	__except(TcFsExceptionHandler(GetExceptionCode()))
	{
		hr = TC_E_EXCEPTION;
	}

	return hr;
}


void CTcFsPlugin::PumpMessages()
{
	MSG msg;
	HWND hWnd = m_dlgProgress.m_hWnd;

	if (hWnd == NULL)
		return;

	while (PeekMessage(&msg, hWnd, 0, 0, PM_REMOVE))
	{
		if (!IsDialogMessage(hWnd, &msg))
		{
			TranslateMessage(&msg);
			DispatchMessage(&msg);
		}
	}
}


int CTcFsPlugin::FsDeleteFileProtectedAnsiCallout(LPCSTR pszRemoteName)
{
	assert(m_dll.fn.FsDeleteFile);
	STRDUP_WITH_FENCE<512>::A sRemoteNameDup(pszRemoteName);
	int res = m_dll.fn.FsDeleteFile(sRemoteNameDup);
	assert(sRemoteNameDup.CheckFenceThrow());
	return res;
}


int CTcFsPlugin::FsDeleteFileProtectedUnicodeCallout(LPCWSTR pszRemoteName)
{
	assert(m_dll.fnW.FsDeleteFileW);
	STRDUP_WITH_FENCE<512>::W sRemoteNameDup(pszRemoteName);
	int res = m_dll.fnW.FsDeleteFileW(sRemoteNameDup);
	assert(sRemoteNameDup.CheckFenceThrow());
	return res;
}


int CTcFsPlugin::FsDeleteFileProtectedUnicodeCalloutWithAnsiConversion(LPCSTR pszRemoteName)
{
	return FsDeleteFileProtectedUnicodeCallout(A2W(pszRemoteName));
}


int CTcFsPlugin::FsDeleteFileProtected(LPCTSTR pszRemoteName)
{
	assert(m_dll.fn.FsDeleteFile || m_dll.fnW.FsDeleteFileW);

	int res;
	bool bUnicode;
	
	bUnicode = m_dll.fn.FsDeleteFile == NULL ||
		(m_dll.fnW.FsDeleteFileW != NULL && g_oShimMgr.GetFlag(CShimManager::SHIMF_FS_FORCE_DELETEFILE_UNICODE_API));

	if (bUnicode)
	{
		res = FsDeleteFileProtectedUnicodeCalloutWithAnsiConversion(pszRemoteName);
	}
	else
	{
		res = FsDeleteFileProtectedAnsiCallout(pszRemoteName);
	}

	return res;
}


HRESULT CTcFsPlugin::DeleteFile(LPCTSTR pszRemoteName)
{
	if (!m_dll.hInstance)
		return HRESULT_FROM_WIN32(ERROR_INVALID_FUNCTION);
	if (m_dll.fn.FsDeleteFile == NULL && m_dll.fnW.FsDeleteFileW == NULL)
		return HRESULT_FROM_WIN32(ERROR_CALL_NOT_IMPLEMENTED);

	HRESULT hr;

	__try
	{
		if (FsDeleteFileProtected(pszRemoteName))
			hr = S_OK;
		else
			hr = E_FAIL;
	}
	__except(TcFsExceptionHandler(GetExceptionCode()))
	{
		hr = TC_E_EXCEPTION;
	}

	return hr;	
}


int CTcFsPlugin::FsRemoveDirProtected(LPCTSTR pszRemoteName)
{
	assert(m_dll.fn.FsRemoveDir || m_dll.fnW.FsRemoveDirW);

	int res;
	bool bUnicode;
	
	bUnicode = m_dll.fn.FsRemoveDir == NULL ||
		(m_dll.fnW.FsRemoveDirW != NULL && g_oShimMgr.GetFlag(CShimManager::SHIMF_FS_FORCE_REMOVEDIR_UNICODE_API));

	if (bUnicode)
	{
		res = FsRemoveDirProtectedUnicodeCalloutWithAnsiConversion(pszRemoteName);
	}
	else
	{
		res = FsRemoveDirProtectedAnsiCallout(pszRemoteName);
	}

	return res;
}


int CTcFsPlugin::FsRemoveDirProtectedAnsiCallout(LPCSTR pszRemoteName)
{
	assert(m_dll.fn.FsRemoveDir);
	STRDUP_WITH_FENCE<512>::A sRemoteNameDup(pszRemoteName);
	int res = m_dll.fn.FsRemoveDir(sRemoteNameDup);
	assert(sRemoteNameDup.CheckFenceThrow());
	return res;
}


int CTcFsPlugin::FsRemoveDirProtectedUnicodeCallout(LPCWSTR pszRemoteName)
{
	assert(m_dll.fnW.FsRemoveDirW);
	STRDUP_WITH_FENCE<512>::W sRemoteNameDup(pszRemoteName);
	int res = m_dll.fnW.FsRemoveDirW(sRemoteNameDup);
	assert(sRemoteNameDup.CheckFenceThrow());
	return res;
}


int CTcFsPlugin::FsRemoveDirProtectedUnicodeCalloutWithAnsiConversion(LPCSTR pszRemoteName)
{
	return FsRemoveDirProtectedUnicodeCallout(A2W(pszRemoteName));
}


HRESULT CTcFsPlugin::RemoveDirectory(LPCTSTR pszRemoteName)
{
	if (!m_dll.hInstance)
		return HRESULT_FROM_WIN32(ERROR_INVALID_FUNCTION);
	if (m_dll.fn.FsRemoveDir == NULL && m_dll.fnW.FsRemoveDirW == NULL)
		return HRESULT_FROM_WIN32(ERROR_CALL_NOT_IMPLEMENTED);

	HRESULT hr;

	__try
	{
		if (FsRemoveDirProtected(pszRemoteName))
			hr = S_OK;
		else
			hr = E_FAIL;
	}
	__except(TcFsExceptionHandler(GetExceptionCode()))
	{
		hr = TC_E_EXCEPTION;
	}

	return hr;	

}


/*static*/ int __stdcall CTcFsPlugin::CryptProc(
	int PluginNr,
	int CryptoNumber,
	int mode,
	char* ConnectionName,
	char* Password,
	int maxlen
)
{
	CTcFsPlugin *pPlugin = PluginFromNr(PluginNr);
	if (!pPlugin) {
		assert(0);
		return FS_FILE_NOTSUPPORTED;
	}

	return pPlugin->CryptProc(CryptoNumber, mode, ConnectionName, Password, maxlen);
}


/*static*/ int __stdcall CTcFsPlugin::CryptProcW(
	int PluginNr,
	int CryptoNumber,
	int mode,
	WCHAR* ConnectionName,
	WCHAR* Password,
	int maxlen
)
{
	int ret;
	W2ABuffer *passwordBuffer = NULL;
	char *passwordA = NULL;
	int maxlenA = 0;
	
	if (Password != NULL)
	{
		passwordBuffer = new W2ABuffer(Password, maxlen);
		passwordA = passwordBuffer->operator LPSTR();
		maxlenA = passwordBuffer->GetMaxLength();
	}

	ret = CryptProc(PluginNr, CryptoNumber, mode, W2ACC(ConnectionName), passwordA, maxlenA);

	if (passwordBuffer != NULL)
	{
		passwordBuffer->WriteBack(Password, maxlen);
		delete passwordBuffer;
	}

	return ret;
}


int CTcFsPlugin::CryptProc(
	int CryptoNumber,
	int mode,
	char* ConnectionName,
	char* Password,
	int maxlen
)
{
	HRESULT hr;
	
	hr = ::CryptProc(mode, ConnectionName, Password, maxlen);

	if (SUCCEEDED(hr))
	{
		return FS_FILE_OK;
	}

	switch (hr)
	{
		case TCCRYPT_E_WRITE:
			return FS_FILE_WRITEERROR;

		case TCCRYPT_E_NOTFOUND:
			return FS_FILE_READERROR;

		case TCCRYPT_E_MASTERPASS_NOT_ENTERED:
			return FS_FILE_NOTFOUND;
	}

	return FS_FILE_NOTSUPPORTED;
}
