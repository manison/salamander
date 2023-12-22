#pragma once


#include "dialogimpl.h"
#include "resource.h"
#include "lang\lang.rh"


class CRequestDlg : public CDialogImpl
{
protected:
	enum { IDD = IDD_INPUT };

	LPTSTR m_pszTitle;
	size_t m_cchTitle;
	LPTSTR m_pszText;
	size_t m_cchText;
	LPTSTR m_pszInput;
	size_t m_cchInput;
	bool m_bPassword;
	bool m_bBrowse;
public:
	CRequestDlg();
	~CRequestDlg()
	{
		assert(m_hWnd == NULL);
	}


	INT_PTR DoModal(HWND hwndParent = NULL)
	{
		return CDialogImpl::DoModal(IDD, hwndParent);
	}

	BEGIN_MSG_MAP()
		ON_WM_INITDIALOG(OnInitDialog)
		ON_COMMAND_ID(IDOK, OnEndDialog)
		ON_COMMAND_ID(IDCANCEL, OnEndDialog)
	END_MSG_MAP()

	BOOL OnInitDialog(HWND hwndCtl);
	void OnEndDialog(UINT uCode, int nId, HWND hwndCtl);

	void SetTitle(LPTSTR pszTitle, size_t cchTitle)
	{
		m_pszTitle = pszTitle;
		m_cchTitle = cchTitle;
	}

	void SetPrompt(LPTSTR pszText, size_t cchText)
	{
		m_pszText = pszText;
		m_cchText = cchText;
	}

	void SetInput(LPTSTR pszInput, size_t cchInput)
	{
		m_pszInput = pszInput;
		m_cchInput = cchInput;
	}

	void SetPasswordMode(bool bPassword)
	{
		m_bPassword = bPassword;
	}

	void SetBrowseMode(bool bBrowse)
	{
		m_bBrowse = bBrowse;
	}
};
