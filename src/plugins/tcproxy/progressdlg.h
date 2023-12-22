#pragma once


#include "resource.h"
#include "lang\lang.rh"
#include "dialogimpl.h"


class CProgressDlg : public CDialogImpl
{
protected:
	enum { IDD = IDD_PROGRESS };

	bool m_bCancelled;
	CGUIProgressBarAbstract *m_pProgress;
	CGUIProgressBarAbstract *m_pProgressTotal;
	UINT m_cTotalItems;
	UINT m_iCurrentItem;

	void SetTexts(LPCTSTR pszSource, LPCTSTR pszDestination);
	void RefreshTotalProgress(int nSinglePct);

public:
	CProgressDlg();
	~CProgressDlg()
	{
		assert(m_hWnd == NULL);
	}


	INT_PTR DoModal(HWND hwndParent = NULL)
	{
		// this dialog should not be run modally
		ASSERT(0);
	}

	HWND Create(HWND hWndParent = NULL);
	
	bool DestroyWindow();

	BEGIN_MSG_MAP()
		ON_WM_INITDIALOG(OnInitDialog)
		ON_COMMAND_ID(IDCANCEL, OnCancel)
	END_MSG_MAP()

	BOOL OnInitDialog(HWND hwndCtl);
	void OnCancel(UINT uCode, int nId, HWND hwndCtl);

	bool IsCancelled() const
	{
		return m_bCancelled;
	}

	void SetProgress(LPCTSTR pszSource, LPCTSTR pszDestination, int nPct);
	
	void SetTotalProgress(LPCTSTR pszSource, LPCTSTR pszDestination, UINT iTotal);
	
	void SetTotalItems(UINT cTotal)
	{
		assert(cTotal > 0);
		m_cTotalItems = cTotal;
	}
	
	UINT GetRemainingItems() const
	{
		return m_cTotalItems - m_iCurrentItem;
	}
};
