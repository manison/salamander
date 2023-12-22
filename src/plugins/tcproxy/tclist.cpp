#include "precomp.h"
#include "tcplug.h"
#include "tclist.h"


static const char* tclistFnNames[] = {
	// mandatory
	// (if number of mandatory fns change, don't forget to modify
	// the Load() method!)	
	"ListLoad",

	// optional
	"ListLoadNext",
	"ListCloseWindow",
	"ListGetDetectString",
	"ListSearchText",
	"ListSearchDialog",
	"ListSendCommand",
	"ListPrint",
	"ListNotificationReceived",
	"ListSetDefaultParams",
	"ListGetPreviewBitmap"
};


CTcListPlugin::CTcListPlugin()
{
}


CTcListPlugin::~CTcListPlugin()
{
}


HRESULT CTcListPlugin::Load(LPCSTR pszFileName)
{
	HRESULT hr;

	hr = LoadInternal(pszFileName, tclistFnNames, 1);
	if (hr == S_OK) {
		
	}
	return hr;
}


HRESULT CTcListPlugin::Unload()
{
	HRESULT hr = _baseClass::Unload();
	if (hr == S_OK) {

	}
	return hr;
}


HRESULT CTcListPlugin::Initialize()
{
	return S_OK;
}


HRESULT CTcListPlugin::SetDefaultParams(ListDefaultParamStruct *dps)
{
	return S_OK;
}


HRESULT CTcListPlugin::SetDefaultParams()
{
	return S_OK;
}


HWND CTcListPlugin::ListLoadProtected(
	__in HWND hwndParent,
	__in LPCTSTR pszFileName,
	__in UINT uFlags
)
{
	assert(m_dll.fn.ListLoad);
	STRDUP_WITH_FENCE<512>::T sFileNameDup(pszFileName);
	HWND res = m_dll.fn.ListLoad(hwndParent, sFileNameDup, uFlags);
	assert(sFileNameDup.CheckFenceThrow());
	return res;
}


HRESULT CTcListPlugin::CreateLister(
	__out HWND *phwndLister,
	__in HWND hwndParent,
	__in LPCTSTR pszFileName,
	__in UINT uFlags
)
{
	if (!m_dll.hInstance)
		return HRESULT_FROM_WIN32(ERROR_INVALID_FUNCTION);
	if (!m_dll.fn.ListLoad)
		return HRESULT_FROM_WIN32(ERROR_CALL_NOT_IMPLEMENTED);

	assert(IsWindow(hwndParent));

	__try
	{
		*phwndLister = ListLoadProtected(hwndParent, pszFileName, uFlags);
	}
	__except(TcListExceptionHandler(GetExceptionCode()))
	{
		return TC_E_EXCEPTION;
	}

	return S_OK;
}


HRESULT CTcListPlugin::DestroyLister(__in HWND hwndLister)
{
	if (!m_dll.hInstance)
		return HRESULT_FROM_WIN32(ERROR_INVALID_FUNCTION);
	
	if (m_dll.fn.ListCloseWindow)
	{
		__try
		{
			m_dll.fn.ListCloseWindow(hwndLister);
		}
		__except(TcListExceptionHandler(GetExceptionCode()))
		{
			return TC_E_EXCEPTION;
		}
	}
	else
	{
		if (!DestroyWindow(hwndLister))
		{
			assert(0);
			return HRESULT_FROM_WIN32(GetLastError());
		}
	}

	return S_OK;
}


HRESULT CTcListPlugin::GetDetectString(
	__out_ecount(nMaxLen) LPTSTR pszDetectString,
	__in int nMaxLen
)
{
	if (!m_dll.hInstance)
		return HRESULT_FROM_WIN32(ERROR_INVALID_FUNCTION);
	
	if (!m_dll.fn.ListGetDetectString)
		return E_NOTIMPL;

	// Fill the buffer with pattern.
	memset(pszDetectString, '\1', nMaxLen);

	__try
	{
		m_dll.fn.ListGetDetectString(pszDetectString, nMaxLen);
	}
	__except(TcListExceptionHandler(GetExceptionCode()))
	{
		return TC_E_EXCEPTION;
	}

	LPSTR s = (LPSTR)pszDetectString;
	LPSTR max = s + nMaxLen*sizeof(TCHAR);
	while (s < max)
	{
		if (*s == '\1')
		{
			break;
		}
		else if (*(WCHAR *)s == L'\0')
		{
			break;
		}
		++s;
	}
	int bytelen = (int)(s - (LPSTR)pszDetectString);

	BOOL bUnicode = IsTextUnicode(pszDetectString, bytelen, NULL);

#ifdef UNICODE
#	error Not implemented.
#else
	if (bUnicode)
	{
		// stupid plugin (LogView) returns Unicode string instead of an ANSI one
		PSTR ansi = (PSTR)_alloca(bytelen);
		int len = WideCharToMultiByte(CP_ACP, 0, (LPCWSTR)pszDetectString,
			bytelen / sizeof(WCHAR), ansi, bytelen, NULL, NULL);
		if (len > 0)
		{
			memcpy(pszDetectString, ansi, len);
			memset(pszDetectString + len, 0, nMaxLen - len);
		}
		else
		{
			return HRESULT_FROM_WIN32(ERROR_INVALID_DATA);
		}
	}
#endif

	return S_OK;
}


HRESULT CTcListPlugin::SendCommand(
	__in HWND hwndLister,
	__in int nCommand,
	__in int nParam
)
{
	if (!m_dll.hInstance)
		return HRESULT_FROM_WIN32(ERROR_INVALID_FUNCTION);
	
	if (!m_dll.fn.ListSendCommand)
		return E_NOTIMPL;

	__try
	{
		if (m_dll.fn.ListSendCommand(hwndLister, nCommand, nParam) == LISTPLUGIN_OK)
		{
			return S_OK;
		}
	}
	__except(TcListExceptionHandler(GetExceptionCode()))
	{
		return TC_E_EXCEPTION;
	}

	return E_FAIL;
}


HRESULT CTcListPlugin::NotificationReceived(
	__in HWND hwndLister,
	__in UINT uMsg,
	__in WPARAM wParam,
	__in LPARAM lParam,
	__out LRESULT &lResult
)
{
	if (!m_dll.hInstance)
		return HRESULT_FROM_WIN32(ERROR_INVALID_FUNCTION);
	
	if (!m_dll.fn.ListSendCommand)
		return E_NOTIMPL;

	__try
	{
		lResult = m_dll.fn.ListNotificationReceived(
			hwndLister,
			uMsg,
			wParam,
			lParam);
	}
	__except(TcListExceptionHandler(GetExceptionCode()))
	{
		return TC_E_EXCEPTION;
	}

	return S_OK;
	
}
