#pragma once


/*
	shim for IECache.wfx

	The plugin does not use provided progress proc but rather implements
	it own progress window. When the progress window is displayed (using
	ShowWindow followed by SetForegroundWindow) the main Salamander's
	window looses activation focus and when the progress window is hidden
	again, the main window sometimes strangely changes its Z-order to some
	bottom most window.
	
	The progress window is created hidden during DllMain.

	The plugin works OK in Total Commander.

	IECache source codes are available. It's written in Delphi but
	uses minimalistic KOL library instead of VCL.
*/


class CShim_IECache_wfx : public CShim
{
private:
	
	static bool IsProgressWindow(HWND hWnd)
	{
		TCHAR szClsName[32];

		GetClassName(hWnd, szClsName, 32);
		if (_tcsicmp(szClsName, _T("obj_Form")) == 0)
		{
			return true;
		}

		return false;
	}
	

	static BOOL WINAPI Hook_SetForegroundWindow(
		HWND hWnd
	)
	{
		if (IsProgressWindow(hWnd))
		{
			return TRUE;
		}

		return SetForegroundWindow(hWnd);
	}


	static BOOL WINAPI Hook_ShowWindow(
		HWND hWnd,
		int nCmdShow
	)
	{
		if (nCmdShow == SW_SHOW && IsProgressWindow(hWnd))
		{
			/*
				do not activate the progress window
				this prevents from stealing the focus from
				the main window
			*/
			nCmdShow = SW_SHOWNA;
		
			SalamanderGeneral->MultiMonCenterWindow(hWnd,
				SalamanderGeneral->GetMainWindowHWND(),
				FALSE);

		}
		
		return ShowWindow(hWnd, nCmdShow);
	}

public:

	static bool Test(CShim::CActivation *pActivation)
	{
		bool bIsOurModule = false;

		if (pActivation->GetType() == CShim::CActivation::ACTIVATION_MODULE)
		{
			bIsOurModule = pActivation->AsModule()->IsModuleNameEqual(TEXT("iecache.wfx"));
		}

		return bIsOurModule;
	}

	static CShim * Create()
	{
		return new CShim_IECache_wfx();
	}

	void Activate(CShim::CActivation *pActivation)
	{
		CShim::Activate(pActivation);

		HMODULE hModule = pActivation->AsModule()->GetModuleHandle();
		
		CModuleShim::HookIat(hModule, "user32.dll",
			"SetForegroundWindow", &Hook_SetForegroundWindow,
			GetProcAddress(GetModuleHandle("user32.dll"), "SetForegroundWindow"));

		CModuleShim::HookIat(hModule, "user32.dll",
			"ShowWindow", &Hook_ShowWindow,
			GetProcAddress(GetModuleHandle("user32.dll"), "ShowWindow"));
	}

	const char * GetName() const
	{
		return "iecache";
	}
};
