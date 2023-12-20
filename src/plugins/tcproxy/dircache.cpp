#include "precomp.h"
#include "tcfs.h"
#include "salplug.h"
#include "globals.h"
#include "utils.h"
#include "shim.h"


extern CShimManager g_oShimMgr;


HRESULT CDirectoryCache::PreCache(const CCopyMoveList &list)
{
	POSITION pos = NULL;
	HRESULT hr = S_OK;

	if (!g_oShimMgr.IsDirCacheDisabled())
	{	
		// build the directory tree from the ground
		pos = list.begin();
		while (pos != list.end())
		{
			const CCopyMoveItem &item = list.at(pos);		
			hr = PushPath(item.GetRemoteFile(), item.GetAttributes(), AS_E_UNKNOWN);
			if (FAILED(hr))
			{
				break;
			}
			pos = list.next(pos);
		}

		// walk the built tree and check the remote directories
		if (SUCCEEDED(hr))
		{
			hr = WalkTreeAndCacheIt("", m_tree.root());
			if (SUCCEEDED(hr))
			{
				// can be S_FALSE
				hr = S_OK;
			}
		}
	}
	
	return hr;
}


HRESULT CDirectoryCache::DirectoryExistsModifyInPlace(LPTSTR pszPath, DWORD dwAttributes)
{
	if (dwAttributes & FILE_ATTRIBUTE_DIRECTORY)
	{
		// it's already directory path
		return DirectoryExists(pszPath);
	}

	SalamanderGeneral->CutDirectory(pszPath);
	return DirectoryExists(pszPath);
}


HRESULT CDirectoryCache::DirectoryExists(LPCTSTR pszPath, DWORD dwAttributes)
{
	TCHAR szDirectory[MAX_PATH];
	
	if (dwAttributes & FILE_ATTRIBUTE_DIRECTORY)
	{
		// it's already directory path
		return DirectoryExists(pszPath);
	}

	// it's file path, cut the file name part
	StringCchCopy(szDirectory, COUNTOF(szDirectory), pszPath);
	SalamanderGeneral->CutDirectory(szDirectory);
	return DirectoryExists(szDirectory);
}


HRESULT CDirectoryCache::DirectoryExists(LPCTSTR pszDirectory)
{
	HRESULT hr;
	POSITION pos;

	if (pszDirectory[0] == '\\' && pszDirectory[1] == '\0')
	{
		// root directory always exists
		return S_OK;
	}

	// look, if we have the directory already in our cache
	pos = (POSITION)LookupDirectory(pszDirectory);
	if (!pos)
	{
		// may be null if precaching is disabled
		return AS_E_UNCACHED;
	}

	hr = m_tree.at(pos).GetExistenceStatus();
	assert(hr == S_OK || hr == S_FALSE);
	return hr;
}


HRESULT CDirectoryCache::PushPath(
	LPCTSTR pszPath,
	DWORD dwAttributes,
	HRESULT hrExistance
)
{
	TCHAR szDirectory[MAX_PATH];
	
	if (dwAttributes & FILE_ATTRIBUTE_DIRECTORY)
	{
		// it's already directory path
		return PushDirectory(pszPath, hrExistance);
	}

	// it's file path, cut the file name part
	StringCchCopy(szDirectory, COUNTOF(szDirectory), pszPath);
	SalamanderGeneral->CutDirectory(szDirectory);
	return PushDirectory(szDirectory, hrExistance);
}


HANDLE CDirectoryCache::LookupDirectory(LPCTSTR pszDirectory)
{
	LPCTSTR pszStart, pszEnd;
	size_t len = 1;
	POSITION posParent, posFind = NULL;

	pszStart = pszDirectory;
	posParent = m_tree.root();
	
	while (posParent && *pszStart)
	{
		if (*pszStart == '\\')
			++pszStart;
		
		pszEnd = pszStart;
		while (*pszEnd != '\0' && *pszEnd != '\\')
		{
			++pszEnd;
		}
		len = pszEnd - pszStart;
		if (len == 0)
		{
			assert(0);
			break;
		}

		posFind = FindBetweenSiblings(posParent, pszStart, (int)len);
		if (!posFind)
		{
			break;
		}

		posParent = m_tree.child(posFind);
		pszStart = pszEnd;
	}	
	
	return (HANDLE)posFind;
}


HRESULT CDirectoryCache::PushDirectory(
	LPCTSTR pszDirectory,
	HRESULT hrExistance
)
{
	LPCTSTR pszStart, pszEnd;
	size_t len = 1;
	POSITION posFind, posParent, posIterator;

	posIterator = m_tree.root();
	posParent = NULL;
	pszStart = pszDirectory;
	
	while (*pszStart)
	{
		if (*pszStart == '\\')
			++pszStart;
		
		pszEnd = pszStart;
		while (*pszEnd != '\0' && *pszEnd != '\\')
		{
			++pszEnd;
		}
		len = pszEnd - pszStart;
		if (len == 0)
			break;

		posFind = FindBetweenSiblings(posIterator, pszStart, (int)len);
		if (posFind == NULL)
		{
			CDirectoryCacheEntry item(pszStart, (int)len, hrExistance);
			posParent = m_tree.insert(posParent, item);
			posIterator = NULL;
		}
		else
		{
			posParent = posFind;
			posIterator = m_tree.child(posParent);
		}
		pszStart = pszEnd;
	}
		
	return S_OK;
}


HRESULT CDirectoryCache::TouchRemoteDirectory(LPCTSTR pszDirectory)
{
	HRESULT hr;
	HANDLE hFind;
	WIN32_FIND_DATA wfd;

	hr = g_oTcFsPlugin.FindFirst(&hFind, pszDirectory, &wfd);
	if (SUCCEEDED(hr))
	{
		g_oTcFsPlugin.FindClose(hFind);
	}
	else
	{
		if (hr == HRESULT_FROM_WIN32(ERROR_NO_MORE_FILES))
		{
			// exists, but empty
			hr = S_OK;
		}
		else
		{
			hr = S_FALSE;
		}
	}

	char s[256];
	sprintf_s(s, sizeof(s), "Touching dir %s [%c]\n", pszDirectory, hr == S_OK ? 'Y' : 'N');
	TRACE_I(s);

	return hr;
}

#ifdef _DEBUG
void CDirectoryCache::PrintTree(int indent, POSITION pos)
{
	char s[512];
	char state[8];
	HRESULT hr;
	
	while (pos)
	{
		if (indent)
			memset(s, '-', indent);

		CDirectoryCacheEntry &item = m_tree.at(pos);

		memset(state, 0, sizeof(state));
		hr = item.GetExistenceStatus();
		if (hr == S_OK)
			state[0] = 'Y';
		else if	(hr == S_FALSE)
			state[0] = 'N';
		else if (hr == AS_E_UNKNOWN)
			state[0] = '?';
		else
			sprintf_s(s, sizeof(s), "0x%08X", hr);

		sprintf_s(s + indent, sizeof(s) - indent, _T(" [%s] %s"),
			state,
			item.GetName());

		TRACE_I(s);

		if (m_tree.child(pos))
		{
			PrintTree(indent + 1, m_tree.child(pos));
		}
		
		pos = m_tree.sibling(pos);
	}
}

void CDirectoryCache::Dump()
{
	PrintTree(0, m_tree.root());	
}
#endif


POSITION CDirectoryCache::FindBetweenSiblings(POSITION pos, LPCTSTR pszPart, int len)
{
	int cmp;
	
	while (pos)
	{
		if (len < 0)
			cmp = m_tree.at(pos).Compare(pszPart);
		else
			cmp = m_tree.at(pos).Compare(pszPart, len);
		
		if (cmp >= 0)
			break;

		pos = m_tree.sibling(pos);
	}

	if (!pos)
		return NULL;

	return cmp == 0 ? pos : NULL;
}


HRESULT CDirectoryCache::WalkTreeAndCacheIt(LPCTSTR pszRoot, POSITION pos)
{
	HRESULT hr;
	HRESULT hrret = S_FALSE;
	TCHAR szPath[MAX_PATH];
	
	while (pos)
	{
		if (m_tree.at(pos).GetExistenceStatus() == AS_E_UNKNOWN)
		{
			StringCchCopy(szPath, COUNTOF(szPath), pszRoot);
			StringCchCat(szPath, COUNTOF(szPath), TEXT("\\"));
			StringCchCat(szPath, COUNTOF(szPath), m_tree.at(pos).GetName());
			
			if (m_tree.child(pos))
			{
				// This is some intermediate level directory,
				// go to the deepest level.
				hr = WalkTreeAndCacheIt(szPath, m_tree.child(pos));
				if (hr == S_FALSE)
				{
					// The deeper levels does not exist,
					// try this level.
					hr = TouchRemoteDirectory(szPath);
				}
			}
			else
			{
				// Deepest dir - touch it.
				hr = TouchRemoteDirectory(szPath);
			}

			m_tree.at(pos).UpdateExistence(hr);

			if (FAILED(hr))
			{
				// Failure has the highest priority and is
				// always propagated to the caller.
				hrret = hr;
			}
			else if (hr == S_OK && SUCCEEDED(hrret))
			{
				// If any of these directory exists, then
				// all upper directories exist as well (S_OK).
				// Only return S_OK if there wasn't error.
				hrret = hr;
			}
		}

		pos = m_tree.sibling(pos);
	}

	return hrret;
}


LPCTSTR CDirectoryCache::GetDirectoryPath(
	HANDLE hDir,
	LPTSTR pszPath,
	size_t cchPath
)
{
	assert(cchPath);
	
	LPTSTR psz = pszPath + cchPath - 1;
	POSITION pos = (POSITION)hDir;
	*psz = '\0';

	while (pos && psz > pszPath)
	{
		psz = StrPrepend(psz, pszPath, m_tree.at(pos).GetName());
		psz = StrPrepend(psz, pszPath, TEXT("\\"));
		pos = m_tree.parent(pos);
	}

	return psz;
}


HANDLE CDirectoryCache::FirstNonExistentDirectory(
	LPCTSTR pszDirQuery,
	int *cNonExistentLevels,
	HRESULT *hr
)
{
	HANDLE hDir;
	POSITION pos;
	POSITION posParent = NULL;
	int cLevels = 0;
	
restart:
	hDir = LookupDirectory(pszDirQuery);
	pos = (POSITION)hDir;
	if (!pos)
	{
		PushDirectory(pszDirQuery, S_FALSE);
		goto restart;
	}
	else if (m_tree.at(pos).GetExistenceStatus() == S_FALSE)
	{
		posParent = m_tree.parent(pos);
		++cLevels;
		while (posParent)
		{
			if (m_tree.at(posParent).GetExistenceStatus() == S_OK)
			{
				break;
			}
			pos = posParent;
			posParent = m_tree.parent(posParent);
			++cLevels;
		}
	}
	else if (m_tree.at(pos).GetExistenceStatus() == S_OK)
	{
		// the directory the caller queries for does exist
		// return NULL to indicate that all lower level directories
		// exist as well
		pos = NULL;
	}

	if (cNonExistentLevels)
		*cNonExistentLevels = cLevels;
	if (hr)
	{
		if (pos)
		{
			*hr = m_tree.at(pos).GetExistenceStatus();
			if (SUCCEEDED(*hr))
			{
				// can be S_FALSE
				*hr = S_OK;
			}
		}
		else
		{
			*hr = S_OK;
		}
	}
	return (HANDLE)pos;
}


void CDirectoryCache::UpdateDirectoryStatus(
	HANDLE hDir,
	HRESULT hrExistence,
	bool bRecursive
)
{
	POSITION pos;

	pos = (POSITION)hDir;
	assert(pos);
	
	m_tree.at(pos).UpdateExistence(hrExistence);
	if (bRecursive)
	{
		pos = m_tree.parent(pos);
		while (pos)
		{
			m_tree.at(pos).UpdateExistence(hrExistence);
			pos = m_tree.parent(pos);
		}
	}
}
