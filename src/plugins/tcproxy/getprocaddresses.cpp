#include "precomp.h"
#include "tcplugin.h"

DWORD GetProcAddresses(
	HINSTANCE hInst,
	FARPROC *functionTableA,
	FARPROC *functionTableW,
	const LPCSTR *names,
	unsigned count,
	unsigned requiredCount
)
{
	FARPROC *pfnMaxA = functionTableA + count;

	while (functionTableA < pfnMaxA)
	{
		LPCSTR name = *names;
		bool unicode = ((DWORD_PTR)name & __PFN_NAME_W_BIT) != 0;
		if (unicode)
		{
			name = (LPCSTR)((DWORD_PTR)name & ~__PFN_NAME_W_BIT);
		}

		*functionTableA = GetProcAddress(hInst, name);
		if (unicode)
		{
			CHAR nameW[256];
			StringCchCopyA(nameW, COUNTOF(nameW), name);
			StringCchCatA(nameW, COUNTOF(nameW), "W");
			*functionTableW = GetProcAddress(hInst, nameW);
		}

		if (requiredCount)
		{
			if (*functionTableA == NULL && *functionTableW == NULL)
			{
				return GetLastError();
			}
			--requiredCount;
		}
		++functionTableA;
		++functionTableW;
		++names;
	}

	return ERROR_SUCCESS;
}
