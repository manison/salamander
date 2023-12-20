#ifndef _TCFS_H
#define _TCFS_H

#pragma once

#include "progressdlg.h"
#include "tcplugin.h"
#include "fence.h"

#define TC_S_EXEC_YOURSELF	MAKE_HRESULT(SEVERITY_SUCCESS, 0x2001, 1)
#define TC_S_EXEC_SYMLINK	MAKE_HRESULT(SEVERITY_SUCCESS, 0x2001, 2)
#define TC_E_READERROR		MAKE_HRESULT(SEVERITY_ERROR,   0x2001, 3)
#define TC_E_WRITEERROR		MAKE_HRESULT(SEVERITY_ERROR,   0x2001, 4)
#define TC_E_UNSUPPORTED	MAKE_HRESULT(SEVERITY_ERROR,   0x2001, 5)
#define TC_E_RESUMEALLOWED	MAKE_HRESULT(SEVERITY_ERROR,   0x2001, 6)
#define TC_E_EXTRACTICODELAYED	MAKE_HRESULT(SEVERITY_ERROR,   0x2001, 7)
#define TC_S_ICONODESTROY	MAKE_HRESULT(SEVERITY_SUCCESS, 0x2001, 8)
#define TC_E_USEDEFAULTICO	MAKE_HRESULT(SEVERITY_ERROR,   0x2001, 9)
// moved to tcplug.h
//#define TC_E_EXCEPTION	MAKE_HRESULT(SEVERITY_ERROR, 0x2001, 10)
//#define TC_E_SILENT		MAKE_HRESULT(SEVERITY_ERROR, 0x2001, 11)
#define TC_E_MKDIRFAIL		MAKE_HRESULT(SEVERITY_ERROR,   0x2001, 12)


#define TC_UNICODE	0
#include "tcfs.inc.h"
#undef TC_UNICODE
#define TC_UNICODE	1
#include "tcfs.inc.h"
#undef TC_UNICODE


class CTcFsPluginEvents
{
public:
	virtual void OnTcFsConnect(LPCTSTR pszPath) = 0;
	virtual void OnTcFsDisconnect() = 0;
	virtual void OnTcFsDetails(LPCTSTR pszDetails) = 0;
	virtual void OnTcFsTransferComplete(LPCTSTR pszSource, LPCTSTR pszDestination) = 0;
	virtual void OnTcFsConnectComplete() = 0;
	virtual void OnTcFsError(LPCTSTR pszError) = 0;
	virtual void OnTcFsOperationComplete(LPCTSTR pszDetails) = 0;
	
	virtual void OnTcFsLog(UINT uMsgType, LPCTSTR pszMessage) = 0;
};


template<typename WIN32_FIND_DATA_T>
struct WIN32_FIND_DATA_WITH_FENCE_T
{
	enum
	{
		PREFENCE_SIZE = 16,
		POSTFENCE_SIZE = 256
	};
	
	UINT PreFence[PREFENCE_SIZE];
	WIN32_FIND_DATA_T FindData;
	UINT PostFence[POSTFENCE_SIZE];

	WIN32_FIND_DATA_WITH_FENCE_T(WIN32_FIND_DATA_T *pFindData = NULL)
	{
		size_t i;
		for (i = 0; i < PREFENCE_SIZE; i++)
			PreFence[i] = PREFENCE_VALUE;
		for (i = 0; i < POSTFENCE_SIZE; i++)
			PostFence[i] = POSTFENCE_VALUE;
		if (pFindData != NULL)
			FindData = *pFindData;
		else
			memset(&FindData, 0, sizeof(WIN32_FIND_DATA_T));
	}

	operator WIN32_FIND_DATA_T& ()
	{
		return FindData;
	}

	operator WIN32_FIND_DATA_T* ()
	{
		return &FindData;
	}

	bool CheckFence()
	{
		size_t i;
		for (i = 0; i < PREFENCE_SIZE; i++)
			if (PreFence[i] != PREFENCE_VALUE)
				return false;
		for (i = 0; i < POSTFENCE_SIZE; i++)
			if (PostFence[i] != POSTFENCE_VALUE)
				return false;
		return true;
	}

	bool CheckFenceThrow()
	{
		if (!CheckFence())
		{
			assert(0);
			RaiseException(EXCEPTION_FENCE_VIOLATION, 0, 0, NULL);
			return false;
		}

		return true;
	}
};


typedef WIN32_FIND_DATA_WITH_FENCE_T<WIN32_FIND_DATA> WIN32_FIND_DATA_WITH_FENCE;
typedef WIN32_FIND_DATA_WITH_FENCE_T<WIN32_FIND_DATAA> WIN32_FIND_DATA_WITH_FENCE_A;
typedef WIN32_FIND_DATA_WITH_FENCE_T<WIN32_FIND_DATAW> WIN32_FIND_DATA_WITH_FENCE_W;


/// Total Commander File System plugin proxy.
class CTcFsPlugin : public TTcPlugin<CTcFsPlugin, TCFSFN, TCFSFNW>
{
protected:
	typedef TTcPlugin<CTcFsPlugin, TCFSFN, TCFSFNW> _baseClass;
	
	/// Progress dialog.
	CProgressDlg m_dlgProgress;

	/// Enable plugin to display the progress window.
	bool m_bProgressEnabled;
	
	/// The filesystem is connected and needs to be
	/// disconnected later.
	bool m_bConnected;

	/// Root path connected by the plugin.
	TCHAR m_szConnectedPath[MAX_PATH];

	/// Callback interface.
	CTcFsPluginEvents *m_pEvents;

	/// Was the Cancel button pressed?
	bool m_bCancelled;

private:
	static int __stdcall ProgressProcACore(
		int PluginNr,
		char* SourceName,
		char* TargetName,
		int PercentDone
	);

protected:
	/// \brief Progress callback function for the plugin.
	static int __stdcall ProgressProc(
		int PluginNr,
		char* SourceName,
		char* TargetName,
		int PercentDone
	);

	static int __stdcall ProgressProcW(
		int PluginNr,
		WCHAR* SourceName,
		WCHAR* TargetName,
		int PercentDone
	);

private:
	static void __stdcall LogProcACore(
		int PluginNr,
		int MsgType,
		char* LogString
	);

protected:
	/// \brief Logging callback function for the plugin.
	static void __stdcall LogProc(
		int PluginNr,
		int MsgType,
		char* LogString
	);

	static void __stdcall LogProcW(
		int PluginNr,
		int MsgType,
		WCHAR* LogString
	);

private:
	static BOOL __stdcall RequestProcACore(
		int PluginNr,
		int RequestType,
		char* CustomTitle,
		char* CustomText,
		char* ReturnedText,
		int maxlen
	);

protected:
	/// \brief Request text callback function for the plugin.
	static BOOL __stdcall RequestProc(
		int PluginNr,
		int RequestType,
		char* CustomTitle,
		char* CustomText,
		char* ReturnedText,
		int maxlen
	);

	static BOOL __stdcall RequestProcW(
		int PluginNr,
		int RequestType,
		WCHAR* CustomTitle,
		WCHAR* CustomText,
		WCHAR* ReturnedText,
		int maxlen
	);

	/// \brief Crypt callback function for the plugin.
	static int __stdcall CryptProc(
		int PluginNr,
		int CryptoNumber,
		int mode,
		char* ConnectionName,
		char* Password,
		int maxlen
	);

	static int __stdcall CryptProcW(
		int PluginNr,
		int CryptoNumber,
		int mode,
		WCHAR* ConnectionName,
		WCHAR* Password,
		int maxlen
	);

	int Progress(char* SourceName, char* TargetName, int PercentDone);

	void Log(int MsgType, char* LogString);

	BOOL Request(
		int RequestType,
		char* CustomTitle,
		char* CustomText,
		char* ReturnedText,
		int maxlen
	);

	int CryptProc(
		int CryptoNumber,
		int mode,
		char* ConnectionName,
		char* Password,
		int maxlen
	);

	static int RegisterPlugin(CTcFsPlugin *pPlugin);
	static CTcFsPlugin* PluginFromNr(int nPlugin);
	static bool UnregisterPlugin(CTcFsPlugin *pPlugin);
#if _WIN64
	class TRegisteredPluginArray : public TDirectArray<CTcFsPlugin *>
	{
	public:
		TRegisteredPluginArray() :
			TDirectArray(8, 8)
		{
		}
	};
	static TRegisteredPluginArray s_oRegisteredPlugins;
	int m_nPluginNr;
#endif

	static bool IsDotOrDotDot(const char *pszPath);

	bool ParseConnectMessage(LPCTSTR pszMessage);
	bool ParseDisconnectMessage(LPCTSTR pszMessage);
	bool ParseDetailsMessage(LPCTSTR pszMessage);

	int TcFsExceptionHandler(DWORD uExceptionCode)
	{
		CloseProgress();
		return TcDefExceptionHandler(uExceptionCode);
	}

	HANDLE FsFindFirstProtected(const char *pszPath, WIN32_FIND_DATA_WITH_FENCE &ProtectedFindData);
	BOOL FsFindNextProtected(HANDLE hFind, WIN32_FIND_DATA_WITH_FENCE &ProtectedFindData);
	HANDLE FsFindFirstProtectedAnsiCallout(const char *pszPath, WIN32_FIND_DATA_WITH_FENCE_A &ProtectedFindData);
	BOOL FsFindNextProtectedAnsiCallout(HANDLE hFind, WIN32_FIND_DATA_WITH_FENCE_A &ProtectedFindData);
	HANDLE FsFindFirstProtectedUnicodeCallout(const WCHAR *pszPath, WIN32_FIND_DATA_WITH_FENCE_W &ProtectedFindData);
	BOOL FsFindNextProtectedUnicodeCallout(HANDLE hFind, WIN32_FIND_DATA_WITH_FENCE_W &ProtectedFindData);
	HANDLE FsFindFirstProtectedUnicodeCalloutWithAnsiConversion(const char *pszPath, WIN32_FIND_DATA_WITH_FENCE_A &ProtectedFindData);
	BOOL FsFindNextProtectedUnicodeCalloutWithAnsiConversion(HANDLE hFind, WIN32_FIND_DATA_WITH_FENCE_A &ProtectedFindData);
	static void ConvertWin32FindDataWToA(const WIN32_FIND_DATAW &src, WIN32_FIND_DATAA &dst);
	static void ConvertWin32FindDataAToW(const WIN32_FIND_DATAA &src, WIN32_FIND_DATAW &dst);
	int FsGetFileProtected(LPCTSTR pszRemoteName, LPCTSTR pszLocalName, UINT uFlags, RemoteInfoStruct *pRI);
	int FsGetFileProtectedAnsiCallout(LPCSTR pszRemoteName, LPCSTR pszLocalName, UINT uFlags, RemoteInfoStruct *pRI);
	int FsGetFileProtectedUnicodeCalloutWithAnsiConversion(LPCSTR pszRemoteName, LPCSTR pszLocalName, UINT uFlags, RemoteInfoStruct *pRI);
	int FsGetFileProtectedUnicodeCallout(LPCWSTR pszRemoteName, LPCWSTR pszLocalName, UINT uFlags, RemoteInfoStruct *pRI);
	int FsPutFileProtected(LPCTSTR pszLocalName, LPCTSTR pszRemoteName, UINT uFlags);
	int FsPutFileProtectedAnsiCallout(LPCSTR pszLocalName, LPCSTR pszRemoteName, UINT uFlags);
	int FsPutFileProtectedUnicodeCalloutWithAnsiConversion(LPCSTR pszLocalName, LPCSTR pszRemoteName, UINT uFlags);
	int FsPutFileProtectedUnicodeCallout(LPCWSTR pszLocalName, LPCWSTR pszRemoteName, UINT uFlags);
	int FsExecuteFileProtected(HWND hWndParent, char *pszRemoteName, const char *pszVerb);
	int FsExecuteFileProtectedAnsiCallout(HWND hWndParent, char *pszRemoteName, const char *pszVerb);
	int FsExecuteFileProtectedUnicodeCalloutWithAnsiConversion(HWND hWndParent, char *pszRemoteName, const char *pszVerb);
	int FsExecuteFileProtectedUnicodeCallout(HWND hWndParent, WCHAR *pszRemoteName, const WCHAR *pszVerb);
	void FsStatusInfoProtected(LPCTSTR pszPath, UINT uStatus, UINT uOperation);
	void FsStatusInfoProtectedAnsiCallout(LPCSTR pszPath, UINT uStatus, UINT uOperation);
	void FsStatusInfoProtectedUnicodeCallout(LPCWSTR pszPath, UINT uStatus, UINT uOperation);
	void FsStatusInfoProtectedUnicodeCalloutWithAnsiConversion(LPCSTR pszPath, UINT uStatus, UINT uOperation);
	int FsDisconnectProtected(LPCTSTR pszPath);
	int FsDeleteFileProtected(LPCTSTR pszRemoteName);
	int FsDeleteFileProtectedAnsiCallout(LPCSTR pszRemoteName);
	int FsDeleteFileProtectedUnicodeCalloutWithAnsiConversion(LPCSTR pszRemoteName);
	int FsDeleteFileProtectedUnicodeCallout(LPCWSTR pszRemoteName);
	int FsRemoveDirProtected(LPCTSTR pszRemoteName);
	int FsRemoveDirProtectedAnsiCallout(LPCSTR pszRemoteName);
	int FsRemoveDirProtectedUnicodeCallout(LPCWSTR pszRemoteName);
	int FsRemoveDirProtectedUnicodeCalloutWithAnsiConversion(LPCSTR pszRemoteName);
	BOOL FsMkDirProtected(LPCTSTR pszNewDir);
	BOOL FsMkDirProtectedAnsiCallout(LPCSTR pszNewDir);
	BOOL FsMkDirProtectedUnicodeCallout(LPCWSTR pszNewDir);
	BOOL FsMkDirProtectedUnicodeCalloutWithAnsiConversion(LPCSTR pszNewDir);
	int FsExtractCustomIconProtected(LPTSTR pszPath, UINT uFlags, HICON *phIcon);
	int FsExtractCustomIconProtectedAnsiCallout(LPSTR pszPath, UINT uFlags, HICON *phIcon);
	int FsExtractCustomIconProtectedUnicodeCallout(LPWSTR pszPath, UINT uFlags, HICON *phIcon);
	int FsExtractCustomIconProtectedUnicodeCalloutWithAnsiConversion(LPSTR pszPath, UINT uFlags, HICON *phIcon);

	void PumpMessages();

	int CryptGetNr()
	{
		return 4;
	}

public:
	/// Contructor.
	CTcFsPlugin();

	/// Destructor.
	~CTcFsPlugin();

	/// \brief Loads the plugin DLL.
	/// \param pszFileName File name of the DLL.
	/// \return If succeeds, return S_OK, otherwise E_xxx code.
	HRESULT Load(LPCTSTR pszFileName);

	/// \brief Unloads the DLL.
	HRESULT Unload();

	/// \brief Initializes the plugin.
	HRESULT Initialize();

	/// \brief Returns name of the file system.
	HRESULT GetRootName(LPTSTR pszName, size_t cchName) const;

	/// \brief Returns raw plugin name (base name of the WFX file).
	HRESULT GetRawName(LPTSTR pszName, size_t cchName) const;
	
	/// \brief Popups the progress window.
	/// \param cTotal Total count of items to process.
	/// \param bForce Force progress even if it is already displayed.
	void PopupProgress(UINT cTotal, bool bForce = false);

	/// \brief Advances total progress.
	/// \param iTotal Index of the item being processed. This must be in
	///        range from zero to number passed to PopupProgress method
	///        minus one.
	/// \param pszSrc Optional path of the source item.
	/// \param pszDst Optional path of the destination item.
	void AdvanceTotalProgress(UINT iTotal, LPCTSTR pszSrc, LPCTSTR pszDst);
	
	/// \brief Closes progress window, that the plugin may have opened.
	/// Should be called after the end of an operation, otherwise the
	/// progress window may remain opened at the foreground.
	HRESULT CloseProgress();

	/// \brief Enables plugin to display the progress window.
	bool EnableProgress(bool bEnable)
	{
		bool bOld = m_bProgressEnabled;
		m_bProgressEnabled = bEnable;
		return bOld;
	}

	/// \brief Disconnects the filesystem if it has been connected.
	HRESULT DisconnectIfNeeded(LPCTSTR pszRoot)
	{
		if (m_bConnected) {
			HRESULT hr;

			hr = Disconnect(pszRoot ? pszRoot : m_szConnectedPath);
			if (SUCCEEDED(hr)) {
				m_bConnected = false;
				if (!pszRoot)
					m_szConnectedPath[0] = TEXT('\0');
			}
			return hr;
		}

		return S_FALSE;
	}

	HRESULT AssignEvents(CTcFsPluginEvents *pEvents)
	{
#pragma warning(push)
#pragma warning(disable : 4311 4312)
		InterlockedExchangePointer((volatile PVOID *)&m_pEvents, pEvents);
#pragma warning(pop)
		return S_OK;
	}

	bool WasOperationCancelled()
	{
		PumpMessages();
		bool bCancelled = m_bCancelled;
		m_bCancelled = false;
		return bCancelled;
	}

	bool HasMkDirCapability()
	{
		return m_dll.fn.FsMkDir != NULL ||
			m_dll.fnW.FsMkDirW != NULL;
	}

	bool HasGetFileCapability()
	{
		return m_dll.fn.FsGetFile != NULL ||
			m_dll.fnW.FsGetFileW != NULL;
	}

	bool HasPutFileCapability()
	{
		return m_dll.fn.FsPutFile != NULL ||
			m_dll.fnW.FsPutFileW != NULL;
	}

	bool HasDeleteFileCapability()
	{
		return m_dll.fn.FsDeleteFile != NULL ||
			m_dll.fnW.FsDeleteFileW != NULL;
	}

	bool NeedsCryptCallback()
	{
		return m_dll.fn.FsSetCryptCallback != NULL ||
			m_dll.fnW.FsSetCryptCallbackW != NULL;
	}

	HRESULT FindFirst(
		HANDLE *phFind,
		const char *pszPath,
		WIN32_FIND_DATA *pFindData
	);
	
	HRESULT FindNext(HANDLE hFind, WIN32_FIND_DATA *pFindData);
	
	HRESULT FindClose(HANDLE hFind);

	HRESULT ExecuteFile(
		HWND hWndParent,
		char *pszPath,
		const char *pszVerb
	);

	HRESULT GetFile(
		LPCTSTR pszRemoteName,
		LPCTSTR pszLocalName,
		UINT uFlags,
		RemoteInfoStruct *pRI
	);

	HRESULT PutFile(
		LPCTSTR pszLocalName,
		LPCTSTR pszRemoteName,
		UINT uFlags
	);

	HRESULT ExtractCustomIcon(
		LPTSTR pszPath,
		UINT uFlags,
		HICON *phIcon
	);

	HRESULT SetDefaultParams(FsDefaultParamStruct* dps);

	HRESULT SetDefaultParams();

	HRESULT StatusInfo(
		LPCTSTR pszPath,
		UINT uStatus,
		UINT uOperation
	);

	HRESULT Disconnect(LPCTSTR pszPath);

	HRESULT MkDir(LPCTSTR pszNewDir);

	HRESULT DeleteFile(LPCTSTR pszRemoteName);

	HRESULT RemoveDirectory(LPCTSTR pszRemoteName);
};

#endif // _TCFS_H
