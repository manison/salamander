/*
	Copyright (c) 2009-2013 Milan Kase <manison@manison.cz>
	Copyright (c) 2010-2013 ALTAP, spol. s r.o.
	
	strconv.h
	Convenience classes to convert ANSI strings to W strings
	and vice versa.
*/

#pragma once


#define STRCONV_STATIC_BUFFER_SIZE	64


class W2A
{
private:
	LPCWSTR m_pstrWideString;
	char m_szStaticBuffer[STRCONV_STATIC_BUFFER_SIZE];
	char *m_pszDynamicBuffer;
	
public:
	W2A(LPCWSTR s);
	~W2A();
	
	operator const char * ();
};


class A2W
{
private:
	const char *m_pszAnsiString;
	WCHAR m_achStaticBuffer[STRCONV_STATIC_BUFFER_SIZE];
	LPWSTR m_pstrDynamicBuffer;

public:
	A2W(const char *s);
	~A2W();

	operator LPCWSTR ();
};


class W2ABuffer
{
private:
	LPSTR m_pszBuffer;
	int m_nMaxLen;

public:
	W2ABuffer(const WCHAR *pwzSource, int nMaxLength);
	W2ABuffer(int nMaxLength);
	~W2ABuffer();

	operator LPSTR ()
	{
		return m_pszBuffer;
	}

	int GetMaxLength()
	{
		return m_nMaxLen;
	}

	void WriteBack(WCHAR *pwzDest, int cchDest);
};


class A2WBuffer
{
private:
	LPWSTR m_pwzBuffer;
	int m_nMaxLen;

public:
	A2WBuffer(const CHAR *pszSource, int nMaxLength);
	A2WBuffer(int nMaxLength);
	~A2WBuffer();

	operator LPWSTR ()
	{
		return m_pwzBuffer;
	}

	int GetMaxLength()
	{
		return m_nMaxLen;
	}

	void WriteBack(CHAR *pwzDest, int cchDest);
};


#ifdef _UNICODE
#	define W2T(s)		s
#	define T2W(s)		s
#else
#	define W2T(s)		W2A(s)
#	define T2W(s)		A2W(s)
#endif

#define W2ACC(w)		(char *)(const char *)W2A(w)
