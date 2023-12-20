/*
	Copyright (c) 2009-2013 Milan Kase <manison@manison.cz>
	Copyright (c) 2010-2013 ALTAP, spol. s r.o.
	
	strconv.cpp
	Convenience classes to convert ANSI strings to W strings
	and vice versa.
*/

#include "precomp.h"
#include "strconv.h"


W2A::W2A(LPCWSTR s)
{
	m_pstrWideString = s;
	m_pszDynamicBuffer = NULL;
}


W2A::~W2A()
{
	delete [] m_pszDynamicBuffer;
}


W2A::operator const char * ()
{
	if (m_pstrWideString == NULL)
	{
		return NULL;
	}

	if (*m_pstrWideString == L'\0')
	{
		return "";
	}

	if (m_pszDynamicBuffer != NULL)
	{
		return m_pszDynamicBuffer;
	}

	int len = WideCharToMultiByte(CP_ACP, WC_NO_BEST_FIT_CHARS, m_pstrWideString, -1,
		m_szStaticBuffer, sizeof(m_szStaticBuffer), NULL, NULL);
	if (len > 0)
	{
		return m_szStaticBuffer;
	}

	len = WideCharToMultiByte(CP_ACP, WC_NO_BEST_FIT_CHARS, m_pstrWideString, -1,
		NULL, 0, NULL, NULL);

	m_pszDynamicBuffer = new char[len];
	WideCharToMultiByte(CP_ACP, WC_NO_BEST_FIT_CHARS, m_pstrWideString, -1,
		m_pszDynamicBuffer, len, NULL, NULL);

	return m_pszDynamicBuffer;
}


////////////////////////////////////////////////////////////////////////////////


A2W::A2W(const char *s)
{
	m_pszAnsiString = s;
	m_pstrDynamicBuffer = NULL;
}


A2W::~A2W()
{
	delete [] m_pstrDynamicBuffer;
}


A2W::operator LPCWSTR ()
{
	if (m_pszAnsiString == NULL)
	{
		return NULL;
	}

	if (*m_pszAnsiString == '\0')
	{
		return L"";
	}

	if (m_pstrDynamicBuffer != NULL)
	{
		return m_pstrDynamicBuffer;
	}

	int len = MultiByteToWideChar(CP_ACP, 0, m_pszAnsiString, -1,
		m_achStaticBuffer, _countof(m_achStaticBuffer));
	if (len > 0)
	{
		return m_achStaticBuffer;
	}

	len = MultiByteToWideChar(CP_ACP, 0, m_pszAnsiString, -1,
		NULL, 0);

	m_pstrDynamicBuffer = new WCHAR[len];
	MultiByteToWideChar(CP_ACP, 0, m_pszAnsiString, -1,
		m_pstrDynamicBuffer, len);

	return m_pstrDynamicBuffer;
}


////////////////////////////////////////////////////////////////////////////////


W2ABuffer::W2ABuffer(const WCHAR *pwzSource, int nMaxLength)
{
	assert(nMaxLength > 0);
	m_nMaxLen = nMaxLength;
	m_pszBuffer = new char[nMaxLength];
	if (nMaxLength > 0)
	{
		if (pwzSource == NULL || *pwzSource == L'\0')
		{
			*m_pszBuffer = '\0';
		}
		else
		{
			WideCharToMultiByte(CP_ACP, WC_NO_BEST_FIT_CHARS,
				pwzSource, -1, m_pszBuffer, nMaxLength, NULL, NULL);
		}
	}
}


W2ABuffer::W2ABuffer(int nMaxLength)
{
	assert(nMaxLength > 0);
	m_nMaxLen = nMaxLength;
	m_pszBuffer = new char[nMaxLength];
	memset(m_pszBuffer, 0, nMaxLength);
}


W2ABuffer::~W2ABuffer()
{
	delete [] m_pszBuffer;
}


void W2ABuffer::WriteBack(WCHAR *pwzDest, int cchDest)
{
	assert(cchDest > 0);
	if (cchDest > 0 && pwzDest != NULL)
	{
		if (m_pszBuffer == NULL || *m_pszBuffer == '\0')
		{
			*pwzDest = L'\0';
		}
		else
		{
			MultiByteToWideChar(CP_ACP, 0, m_pszBuffer, -1, pwzDest, cchDest);
		}
	}
}


////////////////////////////////////////////////////////////////////////////////


A2WBuffer::A2WBuffer(const CHAR *pszSource, int nMaxLength)
{
	assert(nMaxLength > 0);
	m_nMaxLen = nMaxLength;
	m_pwzBuffer = new WCHAR[nMaxLength];
	if (nMaxLength > 0)
	{
		if (pszSource == NULL || *pszSource == '\0')
		{
			*m_pwzBuffer = L'\0';
		}
		else
		{
			MultiByteToWideChar(CP_ACP, 0,
				pszSource, -1, m_pwzBuffer, nMaxLength);
		}
	}
}


A2WBuffer::A2WBuffer(int nMaxLength)
{
	assert(nMaxLength > 0);
	m_nMaxLen = nMaxLength;
	m_pwzBuffer = new WCHAR[nMaxLength];
	memset(m_pwzBuffer, 0, nMaxLength * sizeof(WCHAR));
}


A2WBuffer::~A2WBuffer()
{
	delete [] m_pwzBuffer;
}


void A2WBuffer::WriteBack(CHAR *pszDest, int cchDest)
{
	assert(cchDest > 0);
	if (cchDest > 0 && pszDest != NULL)
	{
		if (m_pwzBuffer == NULL || *m_pwzBuffer == L'\0')
		{
			*pszDest = '\0';
		}
		else
		{
			WideCharToMultiByte(CP_ACP, WC_NO_BEST_FIT_CHARS,
				m_pwzBuffer, -1, pszDest, cchDest, NULL, NULL);
		}
	}
}
