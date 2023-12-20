#pragma once


/*
	shim for NokiaFS.wfx
	
	NokiaFS does not support our mechanism for determining, whether
	a directory exists or not (calling FindFirst on the path) - it simply
	enumerates every path it is passed to it as empty with not returning
	an error. So first thing this shim does is disabling the directory
	cache. However when directory structure is copied/moved to the FS
	the FS tree is unknown (not cached) and we make every directory
	on the path. NokiaFS does not like creating first two levels
	of the FS directory structure (phone name and drive letter). Doing
	so takes the Salamander down. The good news is that TC goes down too :)

	nokia:\phone name\disk letter\folder\structure
	
	The plugin works OK in Total Commander.

	NokiaFS source codes are NOT available.
*/


class CShim_NokiaFS_wfx : public CShim
{
public:

	static bool Test(CShim::CActivation *pActivation)
	{
		bool bIsOurModule = false;

		if (pActivation->GetType() == CShim::CActivation::ACTIVATION_MODULE)
		{
			bIsOurModule = pActivation->AsModule()->IsModuleNameEqual(TEXT("nokiafs.wfx"));
		}
		
		return bIsOurModule;
	}

	static CShim * Create()
	{
		return new CShim_NokiaFS_wfx();
	}

	void Activate(CShim::CActivation *pActivation)
	{
		CShim::Activate(pActivation);
		pActivation->Manager()->DisableDirCache();
	}

	const char * GetName() const
	{
		return "nokiafs";
	}
};
