#include "precomp.h"
#include "shim.h"
#include "globals.h"

#include "shim_IECache.h"
#include "shim_NokiaFS.h"
#include "shim_MediaAudio.h"


const CShimManager::SHIM_REGISTRATION CShimManager::s_aRegistrations[] =
{
	SHIM_REGISTER(CShim_IECache_wfx)
	SHIM_REGISTER(CShim_NokiaFS_wfx)
	SHIM_REGISTER(CShim_MediaAudio_wfx)

	// Terminator entry.
	SHIM_LAST()
};


////////////////////////////////////////////////////////////////////////////////


bool CShim::CModuleActivation::IsModuleNameEqual(
	__in_z PCTSTR pszFirstModuleName,
	__in_z PCTSTR pszOtherModuleName
)
{
	bool bEquals = false;

	PCTSTR pszModuleExt = PathFindExtension(pszFirstModuleName);
	PCTSTR pszOtherExt = PathFindExtension(pszOtherModuleName);
	
	size_t cchModuleName = pszModuleExt - pszFirstModuleName;
	size_t cchOtherName = pszOtherExt - pszOtherModuleName;

	if (cchModuleName == cchOtherName && _tcsnicmp(pszFirstModuleName, pszOtherModuleName, cchModuleName) == 0)
	{
		if (pszOtherExt[0] == TEXT('\0'))
		{
			// Module name parts equal, extension check not required.
			bEquals = true;
		}
		else
		{
			bEquals = _tcsicmp(pszModuleExt, pszOtherExt) == 0;
			if (bEquals)
			{
				// Extensions are equal.
			}
#ifdef _WIN64
			else if (*pszModuleExt == TEXT('.') && *pszOtherExt == TEXT('.'))
			{
				// Threat 64b extension equal to 32b.
				// Eg. 'wfx64' equals 'wfx'

				// Skip the dot.
				++pszModuleExt;
				++pszOtherExt;

				size_t cchModuleExt = _tcslen(pszModuleExt);
				size_t cchOtherExt = _tcslen(pszOtherExt);
				if (cchModuleExt >= 5 && cchOtherExt == cchModuleExt - 2 &&
				    _totlower(pszModuleExt[0]) == TEXT('w') &&
				    _totlower(pszModuleExt[2]) == TEXT('x') &&
				    pszModuleExt[cchModuleExt - 2] == TEXT('6') &&
				    pszModuleExt[cchModuleExt - 1] == TEXT('4'))
				{
					bEquals = _tcsnicmp(pszModuleExt, pszOtherExt, cchOtherExt) == 0;
				}
			}
#endif
		}
	}

	return bEquals;
}


////////////////////////////////////////////////////////////////////////////////


bool CModuleShim::HookIat(
	HMODULE hModule,
	const char *pszModule,
	const char *pszSymbol,
	void *proc,
	void *replaces
)
{
	char *pBaseAddr;
	IMAGE_NT_HEADERS32 *pHeaders;
	IMAGE_IMPORT_DESCRIPTOR *pImportDescr;
	const char *pszDllName;
	IMAGE_THUNK_DATA32 *apLookups;
	IMAGE_THUNK_DATA32 *apThunks;
	IMAGE_IMPORT_BY_NAME *pName;

	pBaseAddr = (char *)hModule;

	pHeaders = (IMAGE_NT_HEADERS32 *)(pBaseAddr + ((IMAGE_DOS_HEADER *)pBaseAddr)->e_lfanew);
	pImportDescr = (IMAGE_IMPORT_DESCRIPTOR *)(pBaseAddr + pHeaders->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_IMPORT].VirtualAddress);

	while (pImportDescr->Name != 0)
	{
		pszDllName = pBaseAddr + pImportDescr->Name;
		if (_stricmp(pszDllName, pszModule) == 0)
		{
			apThunks = (IMAGE_THUNK_DATA32 *)(pBaseAddr + pImportDescr->FirstThunk);

			if (pImportDescr->OriginalFirstThunk == 0)
			{
				// Borland linker?
				while (apThunks->u1.Function)
				{
					if (apThunks->u1.Function == (DWORD)replaces)
					{
						apThunks->u1.Function = (DWORD)proc;
					}
					++apThunks;
				}
			}
			else
			{
				apLookups = (IMAGE_THUNK_DATA32 *)(pBaseAddr + pImportDescr->OriginalFirstThunk);

				while (apLookups->u1.Function)
				{
					if (!(apLookups->u1.Function & IMAGE_ORDINAL_FLAG32))
					{
						pName = (IMAGE_IMPORT_BY_NAME *)(pBaseAddr + apLookups->u1.Function);
						if (strcmp((const char *)&pName->Name[0], pszSymbol) == 0)
						{
							apThunks->u1.Function = (DWORD)proc;	
						}
					}
					++apLookups;
					++apThunks;
				}
			}

		}
		
		++pImportDescr;
	}
	
	return false;
}


bool CModuleShim::IsUPXedImage(HMODULE hModule)
{
	char *pBaseAddr;
	IMAGE_NT_HEADERS32 *pHeaders;
	UINT cSections;
	IMAGE_SECTION_HEADER *pSection;
	static const BYTE UPX_PREFIX[3] = {'U', 'P', 'X'};

	pBaseAddr = (char *)hModule;

	pHeaders = (IMAGE_NT_HEADERS32 *)(pBaseAddr + ((IMAGE_DOS_HEADER *)pBaseAddr)->e_lfanew);

	cSections = pHeaders->FileHeader.NumberOfSections;
	pSection = IMAGE_FIRST_SECTION(pHeaders);
	while (cSections)
	{
		if (memcmp(pSection->Name, UPX_PREFIX, sizeof(UPX_PREFIX)) == 0)
		{
			return true;
		}
		
		++pSection;
		--cSections;
	}

	return false;
}


////////////////////////////////////////////////////////////////////////////////


CShimManager::CShimManager()
{
	m_pShimList = NULL;
}


CShimManager::~CShimManager()
{
	CShim *pNextShim;

	while (m_pShimList)
	{
		pNextShim = m_pShimList->m_pNext;
		delete m_pShimList;
		m_pShimList = pNextShim;
	}
}


void CShimManager::ModuleLoaded(HMODULE hModule)
{
	CShim::CModuleActivation *pModAct = new CShim::CModuleActivation(this, hModule);
	TestAndActivateShim(pModAct);
}


void CShimManager::ModuleUnloaded(HMODULE hModule)
{

}


void CShimManager::ModuleUnloading(HMODULE hModule)
{

}


void CShimManager::FsInitialized(const char *pszFsName)
{
	CShim::CFsActivation *pFsAct = new CShim::CFsActivation(this, pszFsName);
	TestAndActivateShim(pFsAct);
}


bool CShimManager::TestAndActivateShim(CShim::CActivation *pActivation)
{
	bool bSomeShimActivated = false;
	const SHIM_REGISTRATION *pRegistration;
	UINT uMask = 1;

	pRegistration = s_aRegistrations;
	while (pRegistration->Test != NULL)
	{
		if ((m_uActivatedShims & uMask) == 0)
		{
			// This shim is not activated yet, test it right now.
			if (pRegistration->Test(pActivation))
			{
				CShim *pShim = pRegistration->Create();
				ActivateShim(pShim, pActivation);
				m_uActivatedShims |= uMask;
				bSomeShimActivated = true;
			}
		}

		++pRegistration;
		uMask <<= 1;
	}

	if (!bSomeShimActivated)
	{
		delete pActivation;
	}

	return bSomeShimActivated;
}


void CShimManager::ActivateShim(CShim *pShim, CShim::CActivation *pActivation)
{
	CShim *pOld = m_pShimList;
	pShim->m_pNext = pOld;
	m_pShimList = pShim;
	pShim->Activate(pActivation);
}


bool CShimManager::IsShimActive(const char *pszName) const
{
	CShim *pShim = m_pShimList;
	
	while (pShim)
	{
		if (strcmp(pShim->GetName(), pszName) == 0)
		{
			return true;
		}

		pShim = pShim->m_pNext;
	}

	return false;
}
