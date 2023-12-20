#pragma once

#define __PFN_ENTRY(symbol)		PFN_##symbol	symbol;
#define __PFN_NAME(name)		(name)
#ifdef _WIN64
#	define __PFN_NAME_W_BIT		(DWORD_PTR)0x8000000000000000
#else
#	define __PFN_NAME_W_BIT		(DWORD_PTR)0x80000000
#endif
#define __PFN_NAME_W(name)		((LPCSTR)((DWORD_PTR)name | __PFN_NAME_W_BIT))

DWORD GetProcAddresses(
	HINSTANCE hInst,
	FARPROC *functionTableA,
	FARPROC *functionTableW,
	const LPCSTR *names,
	unsigned count,
	unsigned requiredCount
);


HMODULE LoadLibraryWithAlteredSearchDirectory(
	__in LPCTSTR lpFileName
);


void DisplayPluginException(LPCTSTR pszPluginName);


template <class T, class FunctionsA, class FunctionsW>
class TTcPlugin
{
protected:
	struct DLL {
		HINSTANCE hInstance;
		DWORD dwResult;
		LONG cLoads;
		int fLoadTried;
		FunctionsA fn;
		FunctionsW fnW;
	};
	
	DLL m_dll;	///< Stores information about loaded plugin.

	TCHAR m_szPluginPath[MAX_PATH];	///< Full path to the loaded plugin module.
	LPCTSTR m_pszPluginFileName; ///< Pointer to the filename portion of the path.
	
	/// \brief Loads the plugin DLL.
	/// \param pszFileName File name of the DLL.
	/// \return If succeeds, return S_OK, otherwise E_xxx code.
	HRESULT LoadInternal(
		LPCTSTR pszFileName,
		LPCSTR *ppszFnNames,
		unsigned cRequired
	)
	{
		HRESULT hr = S_OK;

		static_assert(sizeof(FunctionsA) / sizeof(FARPROC) == sizeof(FunctionsW) / sizeof(FARPROC), "ANSI and Unicode function struct size must equal");

		if (!m_dll.cLoads && !m_dll.fLoadTried) {
			m_dll.fLoadTried = 1;
			
			m_dll.hInstance = LoadLibraryWithAlteredSearchDirectory(pszFileName);
			
			if (m_dll.hInstance) {
				m_dll.dwResult = GetProcAddresses(
					m_dll.hInstance,
					(FARPROC*)&m_dll.fn,
					(FARPROC*)&m_dll.fnW,
					ppszFnNames,
					sizeof(FunctionsA) / sizeof(FARPROC),
					cRequired);
				
				if (m_dll.dwResult != ERROR_SUCCESS) {
					FreeLibrary(m_dll.hInstance);
					m_dll.hInstance = NULL;
					hr = HRESULT_FROM_WIN32(m_dll.dwResult);
				}
			} else {
				m_dll.dwResult = GetLastError();
				hr = HRESULT_FROM_WIN32(m_dll.dwResult);
			}
		} else {
			if (m_dll.hInstance)
				hr = S_FALSE;
			else
				hr = HRESULT_FROM_WIN32(m_dll.dwResult);
		}
	
		if (m_dll.dwResult == ERROR_SUCCESS) {
			InterlockedIncrement(&m_dll.cLoads);
			StringCchCopy(m_szPluginPath, COUNTOF(m_szPluginPath), pszFileName);
			m_pszPluginFileName = PathFindFileName(m_szPluginPath);
			if (!m_pszPluginFileName)
			{
				m_pszPluginFileName = m_szPluginPath;
			}
		}
	
		return hr;
	}

	static UINT GetIniFileDirectory(LPTSTR szDirectory, UINT cchMax)
	{
		if (SHGetSpecialFolderPath(NULL, szDirectory, CSIDL_APPDATA, TRUE) &&
			PathAppend(szDirectory, _T("Altap\\Altap Salamander\\Total Commander Proxy")))
		{
			DWORD dwAttr = GetFileAttributes(szDirectory);
			bool bOk = true;

			if (dwAttr == INVALID_FILE_ATTRIBUTES)
			{
				bOk = (SHCreateDirectoryEx(NULL, szDirectory, NULL) == NO_ERROR);
			}
			else if (!(dwAttr & FILE_ATTRIBUTE_DIRECTORY))
			{
				bOk = false; // is a file?
			}
			
			if (bOk)
			{
				return (UINT)_tcslen(szDirectory);
			}
		}
		
		return GetWindowsDirectory(szDirectory, cchMax);
	}

	void GetDefaultIniFile(LPTSTR pszIniFile, UINT cchMax)
	{
		UINT uDirLen;

		assert(cchMax > 0);
		*pszIniFile = _T('\0');
		
		uDirLen = GetIniFileDirectory(pszIniFile, cchMax);
		PathAppend(pszIniFile, m_pszPluginFileName);
	
		TCHAR *pszExt = _tcsrchr(pszIniFile, _T('.'));
		if (!pszExt)
			return;

		StringCchCopy(pszExt,
			cchMax - (pszExt - pszIniFile),
			_T(".ini"));
	}

	int TcDefExceptionHandler(DWORD uExceptionCode)
	{
		DisplayPluginException(m_pszPluginFileName);
		return EXCEPTION_EXECUTE_HANDLER;
	}


public:
	/// Contructor.
	TTcPlugin()
	{
		memset(&m_dll, 0, sizeof(m_dll));
		memset(m_szPluginPath, 0, sizeof(m_szPluginPath));
		m_pszPluginFileName = NULL;
	}

	/// Destructor.
	~TTcPlugin()
	{
		Unload();
	}

	/// \brief Unloads the DLL.
	HRESULT Unload()
	{
		if (m_dll.cLoads > 0) {
			if (InterlockedDecrement(&m_dll.cLoads) == 0) {
				FreeLibrary(m_dll.hInstance);
				memset(&m_dll, 0, sizeof(m_dll));
				memset(&m_szPluginPath, 0, sizeof(m_szPluginPath));
				m_pszPluginFileName = NULL;
				return S_OK;
			}

			return S_FALSE;
		}
	
		return HRESULT_FROM_WIN32(ERROR_INVALID_FUNCTION);
	}
	
	bool IsInitialized() const
	{
		return m_dll.hInstance != NULL;
	}
	
	HMODULE GetHModule() const
	{
		return m_dll.hInstance;
	}

	LPCTSTR GetPluginPath() const
	{
		return m_szPluginPath;
	}

	LPCTSTR GetPluginFileName() const
	{
		return m_pszPluginFileName;
	}
};
