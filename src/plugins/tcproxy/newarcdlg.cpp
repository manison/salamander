#include "precomp.h"
#include "tcpack.h"
#include "newarcdlg.h"
#include "globals.h"


CNewArcDlg::CNewArcDlg(PCTSTR pszArcFileName, CTcPackPlugin *pPlugin)
{
	assert(pszArcFileName != NULL);
	assert(pPlugin != NULL);

	m_pszArcFileName = pszArcFileName;
	m_pPlugin = pPlugin;
	m_pArcPathText = NULL;
	m_uPackFlags = 0u;
	m_bRecurseDirs = false;
}


BOOL CNewArcDlg::OnInitDialog(HWND hwndCtl)
{
	SalamanderGeneral->MultiMonCenterWindow(
		m_hWnd,
		GetParent(m_hWnd),
		TRUE);

	m_pArcPathText = SalamanderGUI->AttachStaticText(m_hWnd, IDC_ARCPATH, STF_PATH_ELLIPSIS);
	assert(m_pArcPathText != NULL);
	m_pArcPathText->SetText(m_pszArcFileName);

	CheckDlgButton(IDC_PACKPATHS, true);
	CheckDlgButton(IDC_RECURSEDIRS, true);

	UINT uCaps = m_pPlugin->GetPackerCaps();
	if (!(uCaps & PK_CAPS_ENCRYPT))
	{
		EnableDlgItem(IDC_ENCRYPT, false);
	}

	if (!(uCaps & PK_CAPS_OPTIONS))
	{
		EnableDlgItem(IDC_CONFIG, false);
	}

	return TRUE;
}


void CNewArcDlg::OnEndDialog(UINT uCode, int nId, HWND hwndCtl)
{
	m_uPackFlags = 0u;

	if (IsDlgButtonChecked(IDC_PACKPATHS))
	{
		m_uPackFlags |= PK_PACK_SAVE_PATHS;
	}

	m_bRecurseDirs = IsDlgButtonChecked(IDC_RECURSEDIRS);
	
	if (IsDlgButtonChecked(IDC_ENCRYPT))
	{
		m_uPackFlags |= PK_PACK_ENCRYPT;
	}

	EndDialog(nId);
}


void CNewArcDlg::OnConfigure()
{
	HRESULT hr;

	hr = m_pPlugin->ConfigurePacker(m_hWnd);
	assert(SUCCEEDED(hr));
}
