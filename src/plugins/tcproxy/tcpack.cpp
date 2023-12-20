#include "precomp.h"
#include "tcplug.h"
#include "tcpack.h"
#include "crypt.h"


static const char* tcpackFnNames[] = {
	// mandatory
	// (if number of mandatory fns change, don't forget to modify
	// the Load() method!)
	"OpenArchive",
	"ReadHeader",
	"ProcessFile",
	"CloseArchive",

	// optional
	"PackFiles",
	"DeleteFiles",
	"GetPackerCaps",
	"ConfigurePacker",
	"SetChangeVolProc",
	"SetProcessDataProc",
	"StartMemPack",
	"PackToMem",
	"DoneMemPack",
	"CanYouHandleThisFile",
	"PackSetDefaultParams",
	"ReadHeaderEx",
	"PkSetCryptCallback",
};


CTcPackPlugin::CTcPackPlugin()
{
	m_uCaps = -1;
}


CTcPackPlugin::~CTcPackPlugin()
{
}


HRESULT CTcPackPlugin::Load(LPCSTR pszFileName)
{
	HRESULT hr;

	hr = LoadInternal(pszFileName, tcpackFnNames, 4);
	if (hr == S_OK) {
		
	}
	return hr;
}


HRESULT CTcPackPlugin::Unload()
{
	HRESULT hr = _baseClass::Unload();
	if (hr == S_OK) {

	}
	return hr;
}


HRESULT CTcPackPlugin::Initialize()
{
	if (m_dll.fn.PkSetCryptCallback)
	{
		m_dll.fn.PkSetCryptCallback(CryptProc, CryptGetNr(), CryptGetFlags());
	}
	
	return S_OK;
}


HRESULT CTcPackPlugin::OpenArchive(tOpenArchiveData *pArchiveData, HANDLE *phArchive)
{
	HRESULT hr;
	
	assert(m_dll.fn.OpenArchive);
	if (!m_dll.fn.OpenArchive) {
		// not loaded
		*phArchive = NULL;
		return HRESULT_FROM_WIN32(ERROR_INVALID_FUNCTION);
	}

	*phArchive = m_dll.fn.OpenArchive(pArchiveData);
	if (*phArchive != NULL)
	{
		hr = S_OK;
	}
	else
	{
		hr = MAKE_TCPACK_HRESULT(pArchiveData->OpenResult);
	}

	return hr;
}


HRESULT CTcPackPlugin::CloseArchive(HANDLE hArchive)
{
	int res;
	
	assert(m_dll.fn.CloseArchive);
	if (!m_dll.fn.CloseArchive) {
		// not loaded
		return HRESULT_FROM_WIN32(ERROR_INVALID_FUNCTION);
	}

	res = m_dll.fn.CloseArchive(hArchive);
	return (res == 0) ? S_OK : MAKE_TCPACK_HRESULT(res);
}


HRESULT CTcPackPlugin::ReadHeader(HANDLE hArchive, tHeaderDataEx *pHeaderData)
{
	int res;
	
	assert(m_dll.fn.ReadHeader);
	if (!m_dll.fn.ReadHeader) {
		// not loaded
		return HRESULT_FROM_WIN32(ERROR_INVALID_FUNCTION);
	}

	__try
	{
		if (m_dll.fn.ReadHeaderEx)
		{
			res = m_dll.fn.ReadHeaderEx(hArchive, pHeaderData);
		}
		else
		{
			tHeaderData shortData = {0, };
			res = m_dll.fn.ReadHeader(hArchive, &shortData);
			ShortDataToExData(shortData, *pHeaderData);
		}
	}
	__except(TcPackExceptionHandler(GetExceptionCode()))
	{
		return TC_E_EXCEPTION;
	}

	return (res == 0) ? S_OK : MAKE_TCPACK_HRESULT(res);
}


HRESULT CTcPackPlugin::ProcessFile(
	HANDLE hArchive,
	int nOperation,
	LPCTSTR pszDstPath,
	LPCTSTR pszDstName
)
{
	int res;
	
	assert(m_dll.fn.ProcessFile);
	if (!m_dll.fn.ProcessFile) {
		// not loaded
		return HRESULT_FROM_WIN32(ERROR_INVALID_FUNCTION);
	}

	res = m_dll.fn.ProcessFile(
		hArchive,
		nOperation,
		const_cast<PTSTR>(pszDstPath),
		const_cast<PTSTR>(pszDstName));
	
	return (res == 0) ? S_OK : MAKE_TCPACK_HRESULT(res);
}


HRESULT CTcPackPlugin::SetProcessDataProc(HANDLE hArchive, tProcessDataProc pfn)
{
	assert(m_dll.fn.SetProcessDataProc);
	if (!m_dll.fn.SetProcessDataProc) {
		// not loaded
		return HRESULT_FROM_WIN32(ERROR_INVALID_FUNCTION);
	}

	m_dll.fn.SetProcessDataProc(hArchive, pfn);
	return S_OK;
}


HRESULT CTcPackPlugin::SetChangeVolProc(HANDLE hArchive, tChangeVolProc pfn)
{
	assert(m_dll.fn.SetChangeVolProc);
	if (!m_dll.fn.SetChangeVolProc) {
		// not loaded
		return HRESULT_FROM_WIN32(ERROR_INVALID_FUNCTION);
	}

	m_dll.fn.SetChangeVolProc(hArchive, pfn);
	return S_OK;
}


HRESULT CTcPackPlugin::SetDefaultParams(PackDefaultParamStruct *dps)
{
	if (!m_dll.hInstance)
		return HRESULT_FROM_WIN32(ERROR_INVALID_FUNCTION);
	if (!m_dll.fn.PackSetDefaultParams)
		return HRESULT_FROM_WIN32(ERROR_CALL_NOT_IMPLEMENTED);

	__try
	{
		m_dll.fn.PackSetDefaultParams(dps);
	}
	__except(TcPackExceptionHandler(GetExceptionCode()))
	{
		return TC_E_EXCEPTION;
	}

	return S_OK;
}


HRESULT CTcPackPlugin::SetDefaultParams()
{
	PackDefaultParamStruct dps;

	if (!m_dll.hInstance)
		return HRESULT_FROM_WIN32(ERROR_INVALID_FUNCTION);
	if (!m_dll.fn.PackSetDefaultParams)
		return HRESULT_FROM_WIN32(ERROR_CALL_NOT_IMPLEMENTED);

	memset(&dps, 0, sizeof(FsDefaultParamStruct));

	dps.size = sizeof(PackDefaultParamStruct);
	dps.PluginInterfaceVersionHi = 2;   // interface version
	dps.PluginInterfaceVersionLow =	10; // 2.1
	
	GetDefaultIniFile(dps.DefaultIniName, COUNTOF(dps.DefaultIniName));

	return SetDefaultParams(&dps);
}


void CTcPackPlugin::ShortDataToExData(
	__in const tHeaderData &data,
	__out tHeaderDataEx &exdata
)
{
	StringCbCopyNA(exdata.ArcName, sizeof(exdata.ArcName), data.ArcName, sizeof(data.ArcName));
	StringCbCopyNA(exdata.FileName, sizeof(exdata.FileName), data.FileName, sizeof(data.FileName));
	exdata.Flags = data.Flags;
	exdata.PackSize = data.PackSize;
	exdata.PackSizeHigh = 0;
	exdata.UnpSize = data.UnpSize;
	exdata.UnpSizeHigh = 0;
	exdata.HostOS = data.HostOS;
	exdata.FileCRC = data.FileCRC;
	exdata.FileTime = data.FileTime;
	exdata.UnpVer = data.UnpVer;
	exdata.Method = data.Method;
	exdata.FileAttr = data.FileAttr;
	exdata.CmtBuf = data.CmtBuf;
	exdata.CmtBufSize = data.CmtBufSize;
	exdata.CmtSize = data.CmtSize;
	exdata.CmtState = data.CmtState;
	memset(exdata.Reserved, 0, sizeof(exdata.Reserved));
}


UINT CTcPackPlugin::GetPackerCaps()
{
	if (m_uCaps != -1)
	{
		return m_uCaps;
	}

	assert(m_dll.hInstance);

	if (m_dll.fn.GetPackerCaps)
	{
		__try
		{
			m_uCaps = m_dll.fn.GetPackerCaps();
		}
		__except(TcPackExceptionHandler(GetExceptionCode()))
		{
			m_uCaps = 0;
		}
	}
	else
	{
		m_uCaps = 0;
	}
	
	return m_uCaps;
}


HRESULT CTcPackPlugin::PackFiles(
	PCTSTR pszArchiveFileName,
	PCTSTR pszArchiveRoot,
	PTSTR pszSrcPath,
	PTSTR pszAddList,
	int nFlags
)
{
	if (!m_dll.hInstance)
		return HRESULT_FROM_WIN32(ERROR_INVALID_FUNCTION);
	if (!m_dll.fn.PackFiles)
		return HRESULT_FROM_WIN32(ERROR_CALL_NOT_IMPLEMENTED);
	
	int res;
	TCHAR szArchiveFileNameCopy[1024] = {0, };
	TCHAR szArchiveRootCopy[1024] = {0, };
	
	StringCchCopy(szArchiveFileNameCopy, COUNTOF(szArchiveFileNameCopy), pszArchiveFileName);
	if (pszArchiveRoot)
	{
		StringCchCopy(szArchiveRootCopy, COUNTOF(szArchiveRootCopy), pszArchiveRoot);
	}
	
	__try
	{
		res = m_dll.fn.PackFiles(
			szArchiveFileNameCopy,
			(pszArchiveRoot == NULL) ? NULL : szArchiveRootCopy,
			pszSrcPath,
			pszAddList,
			nFlags);
	}
	__except(TcPackExceptionHandler(GetExceptionCode()))
	{
		return TC_E_EXCEPTION;
	}

	return (res == 0) ? S_OK : MAKE_TCPACK_HRESULT(res); 
}


HRESULT CTcPackPlugin::DeleteFiles(PCTSTR pszArchiveFileName, PTSTR pszDeleteList)
{
	if (!m_dll.hInstance)
		return HRESULT_FROM_WIN32(ERROR_INVALID_FUNCTION);
	if (!m_dll.fn.DeleteFiles)
		return HRESULT_FROM_WIN32(ERROR_CALL_NOT_IMPLEMENTED);
	
	int res;
	TCHAR szArchiveFileNameCopy[1024] = {0, };
	
	StringCchCopy(szArchiveFileNameCopy, COUNTOF(szArchiveFileNameCopy), pszArchiveFileName);

	__try
	{
		res = m_dll.fn.DeleteFiles(szArchiveFileNameCopy, pszDeleteList);
	}
	__except(TcPackExceptionHandler(GetExceptionCode()))
	{
		return TC_E_EXCEPTION;
	}

	return (res == 0) ? S_OK : MAKE_TCPACK_HRESULT(res); 
}


bool CTcPackPlugin::GetTitle(__out_ecount_z(cchMax) PTSTR pszTitle, __in int cchMax)
{
	assert(m_dll.hInstance);

	PTSTR pszExt = PathFindExtension(m_pszPluginFileName);
	StringCchCopyN(pszTitle, cchMax, m_pszPluginFileName, pszExt - m_pszPluginFileName);
	
	return true;
}


HRESULT CTcPackPlugin::ConfigurePacker(HWND hwndParent)
{
	if (!m_dll.hInstance)
		return HRESULT_FROM_WIN32(ERROR_INVALID_FUNCTION);
	if (!m_dll.fn.ConfigurePacker)
		return HRESULT_FROM_WIN32(ERROR_CALL_NOT_IMPLEMENTED);
	
	__try
	{
		m_dll.fn.ConfigurePacker(hwndParent, m_dll.hInstance);
	}
	__except(TcPackExceptionHandler(GetExceptionCode()))
	{
		return TC_E_EXCEPTION;
	}

	return S_OK;	
}


int CTcPackPlugin::CryptProc(
	int CryptoNumber,
	int mode,
	char* ArchiveName,
	char* Password,
	int maxlen
)
{
	HRESULT hr;
	
	hr = ::CryptProc(mode, ArchiveName, Password, maxlen);

	if (SUCCEEDED(hr))
	{
		return 0;
	}

	switch (hr)
	{
		case TCCRYPT_E_WRITE:
			return E_EWRITE;

		case TCCRYPT_E_NOTFOUND:
			return E_EREAD;

		case TCCRYPT_E_MASTERPASS_NOT_ENTERED:
			return E_NO_FILES;
	}

	return E_ECREATE;
}
