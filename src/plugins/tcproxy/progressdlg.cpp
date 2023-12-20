#include "precomp.h"
#include "progressdlg.h"
#include "globals.h"


CProgressDlg::CProgressDlg()
{
	m_bCancelled = false;
	m_pProgress = NULL;
	m_pProgressTotal = NULL;
	m_cTotalItems = 0;
	m_iCurrentItem = 0;
}


BOOL CProgressDlg::OnInitDialog(HWND hwndCtl)
{
	assert(m_pProgress == NULL);
	assert(m_pProgressTotal == NULL);

	m_pProgress = SalamanderGUI->AttachProgressBar(m_hWnd, IDC_BAR);
	m_pProgressTotal = SalamanderGUI->AttachProgressBar(m_hWnd, IDC_BAR_TOTAL);
	m_bCancelled = false;

	SalamanderGeneral->MultiMonCenterWindow(
		m_hWnd, ::GetParent(m_hWnd), TRUE);

	return TRUE;
}


void CProgressDlg::OnCancel(UINT uCode, int nId, HWND hwndCtl)
{
	EnableDlgItem(IDCANCEL, false);

	// Also disable the close button, that has the same function
	// as the Cancel button.
	HMENU hSysMenu = GetSystemMenu(m_hWnd, FALSE);
	if (hSysMenu)
	{
		MENUITEMINFO mii = {0, };
		mii.cbSize = sizeof(MENUITEMINFO);
		mii.fMask = MIIM_STATE;
		mii.fState = MFS_DISABLED;
		SetMenuItemInfo(hSysMenu, SC_CLOSE, FALSE, &mii);
		SetWindowPos(m_hWnd, NULL, 0, 0, 0, 0,
			SWP_NOMOVE|SWP_NOSIZE|SWP_NOZORDER|SWP_NOACTIVATE|
			SWP_FRAMECHANGED|SWP_DRAWFRAME);
	}

	m_bCancelled = true;
}


void CProgressDlg::SetTexts(
	LPCTSTR pszSource,
	LPCTSTR pszDestination
)
{
	// Some plugins only set strings on the first call,
	// on subsequent calls they pass empty strings. Ignore them.
	if (pszSource && *pszSource)
		SetDlgItemText(IDC_SRC, pszSource);
	if (pszDestination && *pszDestination)
		SetDlgItemText(IDC_DST, pszDestination);
}


void CProgressDlg::SetProgress(
	LPCTSTR pszSource,
	LPCTSTR pszDestination,
	int nPct
)
{
	SetTexts(pszSource, pszDestination);
	m_pProgress->SetProgress(nPct*10, NULL);
	RefreshTotalProgress(nPct);
}


void CProgressDlg::SetTotalProgress(
	LPCTSTR pszSource,
	LPCTSTR pszDestination,
	UINT iTotal
)
{
	assert(iTotal <= m_cTotalItems);
	SetTexts(pszSource, pszDestination);
	m_iCurrentItem = iTotal;
	RefreshTotalProgress(0);
}


HWND CProgressDlg::Create(HWND hWndParent)
{
	m_cTotalItems = 0;
	m_iCurrentItem = 0;
	
	if (hWndParent)
		::EnableWindow(hWndParent, FALSE);
	if (CDialogImpl::Create(IDD, hWndParent)) {
		::SetForegroundWindow(m_hWnd);
	} else {
		if (hWndParent)
			::EnableWindow(hWndParent, TRUE);
	}
	return m_hWnd;
}


bool CProgressDlg::DestroyWindow()
{
	assert(m_hWnd);
	
	HWND hWndParent = ::GetParent(m_hWnd);
	if (hWndParent)
		::EnableWindow(hWndParent, TRUE);
	
	if (CDialogImpl::DestroyWindow()) {
		m_pProgress = NULL;
		m_pProgressTotal = NULL;
		m_bCancelled = false;
		return true;
	}

	assert(0);
	return false;
}


void CProgressDlg::RefreshTotalProgress(int nSinglePct)
{
	assert(m_cTotalItems > 0);

	UINT pct;

	if (m_cTotalItems == 0)
	{
		pct = nSinglePct * 10;
	}
	else
	{
		pct = ((m_iCurrentItem * 1000) / m_cTotalItems) + ((nSinglePct * 10) / m_cTotalItems);
	}

	m_pProgressTotal->SetProgress(pct, NULL);
}
