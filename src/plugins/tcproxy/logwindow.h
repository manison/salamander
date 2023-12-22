/*
	Copyright (c) 2007-2014 Milan Kase <manison@manison.cz>

	logwindow.h
	Log window for file system plugins.
*/

#pragma once

#include "dialogimpl.h"
#include "resource.h"
#include "lang\lang.rh"


class CLogWindow : CDialogImpl
{
protected:
	enum { IDD = IDD_FSLOG };

public:
	enum ShowReason
	{
		ReasonUserRequest,
		ReasonMessage,
		ReasonError,
		ReasonConnect
	};

private:

	bool m_bAlreadyShown;
	TCHAR m_szTitle[128];
	RECT m_margins;

	bool CanShow(ShowReason reason);
	void Show();
	void UpdateLayout();
	bool HasText();

public:
	CLogWindow();
	~CLogWindow();

	void Initialize(LPCTSTR pszName);

	BEGIN_MSG_MAP()
		ON_WM_SIZE(OnSize)
		ON_COMMAND_ID_SIMPLE(ID_LOG_COPY, OnCopyLog)
		ON_COMMAND_ID_SIMPLE(ID_LOG_CLEAR, OnClearLog)
		ON_COMMAND_ID_SIMPLE(ID_LOG_CLOSE, OnCloseLog)
		ON_WM_INITDIALOG(OnInitDialog)
		ON_WM_CLOSE(OnClose)
		ON_WM_DESTROY(OnDestroy)
	END_MSG_MAP()

	BOOL OnInitDialog(HWND hwndCtl);
	void OnClose();
	void OnCopyLog();
	void OnClearLog();
	void OnCloseLog();
	void OnSize(UINT uState, int cx, int cy);
	void OnDestroy();

	void Show(ShowReason reason);
	bool HasLog();
	bool DoesConnectClearLog()
	{
		return true;
	}
	void LogMessage(LPCTSTR pszMessage);
	void Clear();
};
