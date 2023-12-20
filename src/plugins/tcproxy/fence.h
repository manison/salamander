#ifndef _FENCE_H
#define _FENCE_H

#pragma once


#define EXCEPTION_FENCE_VIOLATION	(0xFEC0EEEE & ~(1 << 28))


enum
{
	PREFENCE_VALUE =  0xFEC1FEC1,
	POSTFENCE_VALUE = 0xFEC3FEC3,
};


struct ANSI_CHAR_TRAITS
{
	typedef char XCHAR;

	static HRESULT Copy(char *pszDest, size_t cchDest, const char *pszSrc)
	{
		return StringCchCopyExA(pszDest, cchDest, pszSrc, NULL, NULL,
			STRSAFE_FILL_BEHIND_NULL | 'x' |
			STRSAFE_IGNORE_NULLS);
	}
};


struct WIDE_CHAR_TRAITS
{
	typedef WCHAR XCHAR;

	static HRESULT Copy(WCHAR *pszDest, size_t cchDest, const WCHAR *pszSrc)
	{
		return StringCchCopyExW(pszDest, cchDest, pszSrc, NULL, NULL,
			STRSAFE_FILL_BEHIND_NULL | 'x' |
			STRSAFE_IGNORE_NULLS);
	}
};


#ifdef _UNICODE
#	define T_CHAR_TRAITS	WIDE_CHAR_TRAITS
#else
#	define T_CHAR_TRAITS	ANSI_CHAR_TRAITS
#endif


template<typename CHAR_TRAITS, size_t size>
struct STRDUP_WITH_FENCE_T
{
	typedef typename CHAR_TRAITS::XCHAR XCHAR;

	UINT PreFence[1];
	XCHAR StringData[size];
	UINT PostFence[16];

	STRDUP_WITH_FENCE_T(const XCHAR *s)
	{
		size_t i;
		for (i = 0; i < _countof(PreFence); i++)
			PreFence[i] = PREFENCE_VALUE;
		CHAR_TRAITS::Copy(StringData, _countof(StringData), s);
		for (i = 0; i < _countof(PostFence); i++)
			PostFence[i] = POSTFENCE_VALUE;
	}

	operator XCHAR* ()
	{
		return StringData;
	}

	bool CheckFence()
	{
		size_t i;
		for (i = 0; i < _countof(PreFence); i++)
			if (PreFence[i] != PREFENCE_VALUE)
				return false;
		for (i = 0; i < _countof(PostFence); i++)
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


template<size_t size>
struct STRDUP_WITH_FENCE
{
	typedef STRDUP_WITH_FENCE_T<ANSI_CHAR_TRAITS, size> A;
	typedef STRDUP_WITH_FENCE_T<WIDE_CHAR_TRAITS, size> W;
	typedef STRDUP_WITH_FENCE_T<T_CHAR_TRAITS, size> T;
};


#endif /* _FENCE_H */
