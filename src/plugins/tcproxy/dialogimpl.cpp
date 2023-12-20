#include "precomp.h"
#include "dialogimpl.h"

extern HINSTANCE GetLangInstance();

static INT_PTR CALLBACK DialogProc(
	HWND hDlg,
	UINT uMsg,
	WPARAM wParam,
	LPARAM lParam
)
{
	CDialogImpl *dlg;

	if (uMsg == WM_INITDIALOG) {
		ASSERT(lParam);
		dlg = (CDialogImpl*)lParam;
		dlg->m_hWnd = hDlg;
#pragma warning(push)
#pragma warning(disable : 4244)
		SetWindowLongPtr(hDlg, DWLP_USER, (LONG_PTR)lParam);
#pragma warning(pop)
	} else {
#pragma warning(push)
#pragma warning(disable : 4312)
		dlg = reinterpret_cast<CDialogImpl*>(GetWindowLongPtr(hDlg, DWLP_USER));	
#pragma warning(pop)
		if (uMsg == WM_NCDESTROY) {
			SetWindowLongPtr(hDlg, DWLP_USER, NULL);
		}
	}

	if (dlg)
		return dlg->DialogProc(uMsg, wParam, lParam);
	else
		return FALSE;
}

INT_PTR CDialogImpl::DoModal(int nIdResourceTemplate, HWND hwndParent)
{
	m_bModal = true;
	return ::DialogBoxParam(GetLangInstance(), MAKEINTRESOURCE(nIdResourceTemplate),
		hwndParent, ::DialogProc, (LPARAM)this);	
}

HWND CDialogImpl::Create(int nIdResourceTemplate, HWND hwndParent)
{
	m_bModal = false;
	return ::CreateDialogParam(GetLangInstance(),MAKEINTRESOURCE(nIdResourceTemplate),
		hwndParent, ::DialogProc, (LPARAM)this);
}
