#include "precomp.h"
#include "requestdlg.h"
#include "globals.h"
#include "verinfo.h"


CRequestDlg::CRequestDlg()
{
	m_pszText = NULL;
	m_cchText = 0;
	m_pszTitle = NULL;
	m_cchTitle = 0;
	m_pszInput = NULL;
	m_cchInput = 0;
	m_bPassword = false;
	m_bBrowse = false;
}


BOOL CRequestDlg::OnInitDialog(HWND hwndCtl)
{
	SalamanderGeneral->MultiMonCenterWindow(
		m_hWnd,
		GetParent(m_hWnd),
		TRUE);

	if (m_pszText)
		SetDlgItemText(IDC_TEXT, m_pszText);

	if (m_pszTitle)
		::SetWindowText(m_hWnd, m_pszTitle);

	if (m_pszInput)
		SetDlgItemText(IDC_EDIT, m_pszInput);

	if (m_bPassword) {
		DWORD dwMajor, dwMinor;
		HRESULT hr = GetCommCtrlVersion(&dwMajor, &dwMinor);
		if (SUCCEEDED(hr) && dwMajor >= 6) {
			// black circle with commctrl6+
			::SendDlgItemMessageW(m_hWnd, IDC_EDIT,
				EM_SETPASSWORDCHAR, 0x25cf, 0);
		} else {
			SendDlgItemMessage(IDC_EDIT, EM_SETPASSWORDCHAR,
				'*', 0);
		}
	}

	if (m_bBrowse) {

	} else {
		RECT rcEdit, rcBrowse;
		HWND hEdit, hBrowse;
		
		hBrowse = GetDlgItem(IDC_BROWSE);
		assert(::IsWindow(hBrowse));
		hEdit = GetDlgItem(IDC_EDIT);
		assert(::IsWindow(hEdit));

		::GetWindowRect(hEdit, &rcEdit);
		::GetWindowRect(hBrowse, &rcBrowse);
		::MapWindowPoints(HWND_DESKTOP, m_hWnd, (LPPOINT)&rcEdit, 2);
		::MapWindowPoints(HWND_DESKTOP, m_hWnd, (LPPOINT)&rcBrowse, 2);

		::SetWindowPos(hEdit, NULL, 0, 0, rcBrowse.right - rcEdit.left,
			rcEdit.bottom - rcEdit.top,
			SWP_NOMOVE|SWP_NOZORDER|SWP_NOACTIVATE|SWP_NOOWNERZORDER);

		::ShowWindow(hBrowse, SW_HIDE);
	}

	return TRUE;
}


void CRequestDlg::OnEndDialog(UINT uCode, int nId, HWND hwndCtl)
{
	if (m_pszInput)
		GetDlgItemText(IDC_EDIT, m_pszInput, (int)m_cchInput);

	EndDialog(nId);
}
