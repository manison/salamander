#include "precomp.h"
#include "dynlist.h"


CDynamicStringList::CDynamicStringList()
{
	m_cchAlloc = 65536;
	m_cchLen = 0;
	m_pList = (TCHAR *)malloc(m_cchAlloc * sizeof(TCHAR));
	if (m_pList != NULL)
	{
		memset(m_pList, 0, m_cchAlloc * sizeof(TCHAR));
	}
}


CDynamicStringList::~CDynamicStringList()
{
	if (m_pList != NULL)
	{
		free(m_pList);
	}
}


bool CDynamicStringList::Append(PCTSTR s)
{
	if (m_pList == NULL)
	{
		return false;
	}

	size_t cchItemLen = _tcslen(s) + 1;
	if (cchItemLen >= GetFreeChars())
	{
		size_t cchNewAlloc;
		if (m_cchAlloc <= 1024*1024)
		{
			cchNewAlloc = 2*m_cchAlloc;
		}
		else
		{
			cchNewAlloc = m_cchAlloc + 1024*1024;
		}

		TCHAR *pNewList = (TCHAR *)realloc(m_pList, cchNewAlloc * sizeof(TCHAR));
		if (pNewList == NULL)
		{
			return false;
		}

		memset(pNewList + m_cchLen, 0, (cchNewAlloc - m_cchAlloc) * sizeof(TCHAR));
		m_cchAlloc = cchNewAlloc;
		m_pList = pNewList;		
	}

	memcpy(m_pList + m_cchLen, s, cchItemLen * sizeof(TCHAR));
	m_cchLen += cchItemLen;

	return true;
}
