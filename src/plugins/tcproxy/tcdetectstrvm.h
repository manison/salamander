#pragma once

class DetectFunctionTable :
	public DetectString::FunctionLookupTable,
	public DetectString::FunctionTable
{
protected:
	enum FnIndex
	{
		FnArrayOperator,
		FnExt,
		FnSize,
		FnFind,
		FnFindi,
		FnForce,
		FnMultimedia
	};

	struct FUNCTION
	{
		const _TCHAR *name;
	};

	static const FUNCTION s_fns[];
	
	_TCHAR *m_pszFileName;
	void *m_pContent;
	size_t m_cbContent;
	bool m_bCachedFileSize;
	int m_nFileSize;
	const _TCHAR *m_pszExt;
	
	const _TCHAR * GetFileExtension();
	int GetFileSize();
	bool GetFileContent(size_t i, unsigned &b);
	int SearchFileContent(const _TCHAR *s, bool bCaseSensitive);
	const void * GetContent();

	static const char * DetectStrStr(const char *s1, const char *s2, size_t len2);
	static const char * DetectStrStrI(const char *s1, const char *s2, size_t len2);
public:
	DetectFunctionTable()
	{
		m_pszFileName = NULL;
		m_pContent = NULL;
		m_cbContent = 0;
		m_bCachedFileSize = false;
		m_nFileSize = 0;
		m_pszExt = NULL;
	}

	~DetectFunctionTable()
	{
		Close();
	}

	bool Open(const _TCHAR *pszFileName);
	void Close();
	
	virtual int LookupFunction(const DetectString::FunctionNode &fn);
	virtual int Call(int iFunction, DetectString::Stack &stack);

	/// Tries to extract extensions from the detect string.
	/// \param pszDetectString The TC lister detect string.
	/// \param pszExts Buffer where the list of extensions should be stored.
	/// \param cchExtMax Size of the buffer, in TCHARs.
	/// \param bWildcards Whether to use wildcards in the list (*.EXT1;*.EXT2)
	///        or not (EXT1;EXT2).
	/// \note The method looks for EXT="xxx" syntax.
	static void ExtractExtensions(
		__in_z PCTSTR pszDetectString,
		__out_ecount_z(cchExtMax) PTSTR pszExts,
		__in size_t cchExtMax,
		__in bool bWildcards);
};
