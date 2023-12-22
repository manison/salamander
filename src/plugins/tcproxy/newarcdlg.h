#pragma once


#include "dialogimpl.h"
#include "resource.h"
#include "lang\lang.rh"


class CNewArcDlg : public CDialogImpl
{
protected:
	enum { IDD = IDD_NEWARC };

	PCTSTR m_pszArcFileName;
	CGUIStaticTextAbstract *m_pArcPathText;
	CTcPackPlugin *m_pPlugin;
	UINT m_uPackFlags;
	bool m_bRecurseDirs;

public:
	CNewArcDlg(PCTSTR pszArcFileName, CTcPackPlugin *pPlugin);
	~CNewArcDlg()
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
		ON_COMMAND_ID_SIMPLE(IDC_CONFIG, OnConfigure)
	END_MSG_MAP()

	BOOL OnInitDialog(HWND hwndCtl);
	void OnEndDialog(UINT uCode, int nId, HWND hwndCtl);
	void OnConfigure();

	UINT GetPackFlags() const
	{
		return m_uPackFlags;
	}

	bool RecurseDirs() const
	{
		return m_bRecurseDirs;
	}
};
