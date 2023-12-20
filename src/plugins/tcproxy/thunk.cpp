/*
	Total Commander Proxy Plugin for Altap Salamander

	Copyright (c) 2007-2013 Milan Kase <manison@manison.cz>

	thunk.cpp
	Contains thunking code for callbacks to class member methods.
*/

#include "precomp.h"
#include "thunk.h"


static HANDLE g_hThunkHeap;


/// Marker that the CRT heap (malloc/free) is used to allocate thunk instead
/// of the extra heap.
#define CRT_HEAP		((HANDLE)(-1))


void * WINAPI AllocThunk(DWORD size)
{
	BYTE *ptr;

	if (g_hThunkHeap == NULL)
	{
		if (IsProcessorFeaturePresent(PF_NX_ENABLED))
		{
			HANDLE hThunkHeap = HeapCreate(
				HEAP_CREATE_ENABLE_EXECUTE | HEAP_GENERATE_EXCEPTIONS,
				0,
				60000);
			assert(hThunkHeap != NULL);
			if (InterlockedCompareExchangePointer(&g_hThunkHeap, hThunkHeap, NULL) != NULL)
			{
				HeapDestroy(hThunkHeap);
			}
		}
		else
		{
			g_hThunkHeap = CRT_HEAP;
		}
	}

	if (g_hThunkHeap == CRT_HEAP)
	{
		ptr = reinterpret_cast<BYTE *>(malloc(size));
	}
	else
	{
		ptr = reinterpret_cast<BYTE *>(HeapAlloc(g_hThunkHeap, 0, size));
	}

	return ptr;
}


void WINAPI FreeThunk(void *pThunk)
{
	if (pThunk == NULL)
	{
		return;
	}

	if (g_hThunkHeap == CRT_HEAP)
	{
		free(pThunk);
	}
	else
	{
		assert(g_hThunkHeap != NULL);
		BOOL bFree = HeapFree(g_hThunkHeap, 0, pThunk);
		assert(bFree);
	}
}


void WINAPI FreeThunkPool(void)
{
	if (g_hThunkHeap != NULL && g_hThunkHeap != CRT_HEAP)
	{
		BOOL bDestroy = HeapDestroy(g_hThunkHeap);
		assert(bDestroy);
	}
}
