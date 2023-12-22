/*
	Copyright (c) 2007-2014 Milan Kase <manison@manison.cz>

	logwindow.cpp
	Log window for file system plugins.
*/

#include "precomp.h"
#include "lang\lang.rh"
#include "globals.h"
#include "logwindow.h"


CLogWindow::CLogWindow()
{
	m_bAlreadyShown = false;
	m_szTitle[0] = _T('\0');
}


CLogWindow::~CLogWindow()
{
	if (m_hWnd != NULL)
	{
		DestroyWindow();
	}
	
	assert(m_hWnd == NULL);
}


void CLogWindow::Initialize(LPCTSTR pszName)
{
	if (pszName != NULL && *pszName != _T('\0'))
	{
		StringCchPrintf(m_szTitle, COUNTOF(m_szTitle),
			SalamanderGeneral->LoadStr(GetLangInstance(), IDS_LOGWINDOWTITLE),
			pszName);
	}

	m_hWnd = Create(IDD);
}


void CLogWindow::Show(ShowReason reason)
{
	assert(m_hWnd);
	
	if (!CanShow(reason))
	{
		return;
	}

	Show();
}


void CLogWindow::Show()
{
	if (!m_bAlreadyShown)
	{
		SalamanderGeneral->MultiMonCenterWindow(
			m_hWnd,
			SalamanderGeneral->GetMainWindowHWND(),
			TRUE);
		m_bAlreadyShown = true;
	}

	if (!IsWindowVisible())
	{
		ShowWindow(SW_SHOWDEFAULT);
	}
	else if (IsWindowMinimized())
	{
		ShowWindow(SW_RESTORE);
	}
	else
	{
		::SetActiveWindow(m_hWnd);
	}
}


bool CLogWindow::CanShow(ShowReason reason)
{
	bool can = (reason == ReasonUserRequest || (reason == ReasonError && HasText()));
	return can;
}


BOOL CLogWindow::OnInitDialog(HWND hwndCtl)
{
	if (m_szTitle[0] != _T('\0'))
	{
		SetWindowText(m_szTitle);
	}

	HWND hEdit = GetDlgItem(IDC_LOG);
	assert(hEdit);
	RECT rcWnd;
	GetWindowRect(hEdit, &m_margins);
	MapWindowRect(NULL, m_hWnd, &m_margins);
	GetClientRect(m_hWnd, &rcWnd);
	m_margins.right = rcWnd.right - m_margins.right;
	m_margins.bottom = rcWnd.bottom - m_margins.bottom;

	HICON hicoSmall = (HICON)LoadImage(g_hInstance, MAKEINTRESOURCE(IDI_FLAG), IMAGE_ICON, 16, 16, 0);
	HICON hicoLarge = (HICON)LoadImage(g_hInstance, MAKEINTRESOURCE(IDI_FLAG), IMAGE_ICON, 32, 32, 0);
	SetIcon(ICON_SMALL, hicoSmall);
	SetIcon(ICON_BIG, hicoLarge);

	return TRUE;
}


bool CLogWindow::HasLog()
{
	return true;
}


bool CLogWindow::HasText()
{
	return ::GetWindowTextLength(m_hWnd) > 0;
}


void CLogWindow::LogMessage(LPCTSTR pszMessage)
{
	if (pszMessage != NULL && *pszMessage != _T('\0'))
	{
		HWND hEdit = GetDlgItem(IDC_LOG);
		assert(hEdit);
		int len = ::GetWindowTextLength(hEdit);
		::SendMessage(hEdit, EM_SETSEL, len, len);
		::SendMessage(hEdit, EM_REPLACESEL, FALSE, (LPARAM)pszMessage);
		::SendMessage(hEdit, EM_REPLACESEL, FALSE, (LPARAM)"\r\n");
	}
}


void CLogWindow::OnClose()
{
	ShowWindow(SW_HIDE);
}


void CLogWindow::OnCopyLog()
{
	SendDlgItemMessage(IDC_LOG, WM_COPY);
}


void CLogWindow::OnClearLog()
{
	Clear();
}


void CLogWindow::OnCloseLog()
{
	::PostMessage(m_hWnd, WM_CLOSE, 0, 0);
}


void CLogWindow::OnSize(UINT uState, int cx, int cy)
{
	if (uState != SIZE_MINIMIZED)
	{
		bool bVisible = IsWindowVisible();
		if (bVisible)
		{
			SetRedraw(false);
		}

		UpdateLayout();

		if (bVisible)
		{
			SetRedraw(true);
		}

		RedrawWindow(NULL, NULL, RDW_ERASE | RDW_INVALIDATE | RDW_UPDATENOW | RDW_ALLCHILDREN);
	}
}


void CLogWindow::UpdateLayout()
{
	HWND hEdit = GetDlgItem(IDC_LOG);
	assert(hEdit);

	RECT rcWnd;
	::GetClientRect(m_hWnd, &rcWnd);

	::SetWindowPos(hEdit, NULL, m_margins.left, m_margins.top,
		rcWnd.right - m_margins.left - m_margins.right,
		rcWnd.bottom - m_margins.top - m_margins.bottom,
		SWP_NOZORDER | SWP_NOACTIVATE | SWP_NOMOVE);
}


void CLogWindow::OnDestroy()
{
	HICON hico;
	hico = SetIcon(ICON_SMALL, NULL);
	assert(hico);
	DestroyIcon(hico);
	hico = SetIcon(ICON_BIG, NULL);
	assert(hico);
	DestroyIcon(hico);
}


void CLogWindow::Clear()
{
	SetDlgItemText(IDC_LOG, _T(""));
}
