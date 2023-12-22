#include "precomp.h"
#include "resource.h"
#include "salplug.h"
#include "tclist.h"
#include "globals.h"
#include "utils.h"
#include "lang\lang.rh"
#include "dialogimpl.h"


#ifndef itm_center
// removed from newer SDK
// define it here to maintain backward compatibility
#	define itm_center	0xFFF9
#endif


static CWindowQueue g_oViewerWindowQueue("tcproxy");    // seznam vsech oken viewru
static CThreadQueue g_oThreadQueue("tcproxy");          // seznam vsech threadu oken


enum CViewerWindowEnablerEnum
{
  vweAlwaysEnabled,    // zero index is reserved
  vweCut,
  vwePaste,
  vweCount
};


class CViewerWindow: public CWindow
{
public:
	/// Handle to the lock object (signalled when the file is closed).
	HANDLE m_hLock;
	
	/// Path to the file to view.
	TCHAR m_szFileName[MAX_PATH];

	/// Handle to the TC lister window.
	HWND m_hwndRenderer;

	/// Current viewing position, in percents.
	int m_nPercents;

	HICON m_hSmallIcon;
	HICON m_hBigIcon;

	HMENU m_hMenu;

	int EnumFilesSourceUID;    // UID zdroje pro enumeraci souboru ve vieweru
	int EnumFilesCurrentIndex; // index aktualniho souboru ve vieweru ve zdroji

public:
	CViewerWindow(int enumFilesSourceUID, int enumFilesCurrentIndex);

	HANDLE GetLock();

	// je-li 'setLock' TRUE, dojde k nastaveni 'Lock' do signaled stavu (je
	// potreba po zavreni souboru)
	void OpenFile(
		__in_z PCTSTR pszFileName,
		__in bool bSetLock = true);

protected:
	virtual LRESULT WindowProc(UINT uMsg, WPARAM wParam, LPARAM lParam);

	void LayoutWindows();

	bool CreateRenderer();
	void DestroyRenderer();
	void UpdateLayout();

	void OnTcSetPercent(int nPercent);

	/// The WM_CREATE message handler.
	bool OnCreate();

	void OnGoToPercent();
	void OnEditCopyAsText();
	void OnEditSelectAll();
};


class CViewerThread: public CThread
{
protected:
	/// Path to the file to view.
	TCHAR m_szFileName[MAX_PATH];

	int Left, Top, Width, Height;
	UINT ShowCmd;
	BOOL AlwaysOnTop;
	BOOL ReturnLock;

	HANDLE Continue; // po naplneni nasledujicich navratovych hodnot se tento event prepne do "signaled"
	HANDLE *Lock;
	BOOL *LockOwner;
	BOOL *Success;

	int EnumFilesSourceUID;    // UID zdroje pro enumeraci souboru ve vieweru
	int EnumFilesCurrentIndex; // index prvniho souboru ve vieweru ve zdroji

	void CreateTitleForWindow(__out_ecount(cchMax) PTSTR pszTitle, __in size_t cchMax);

public:
	CViewerThread(
		__in_z PCTSTR pszFileName,
		int left, int top, int width, int height,
		UINT showCmd, BOOL alwaysOnTop, BOOL returnLock,
		HANDLE *lock, BOOL *lockOwner, HANDLE contEvent,
		BOOL *success, int enumFilesSourceUID,
		int enumFilesCurrentIndex): CThread("TC Proxy Viewer")
	{
		StringCchCopy(m_szFileName, COUNTOF(m_szFileName), pszFileName);
		Left = left;
		Top = top;
		Width = width;
		Height = height;
		ShowCmd = showCmd;
		AlwaysOnTop = alwaysOnTop;
		ReturnLock = returnLock;

		Continue = contEvent;
		Lock = lock;
		LockOwner = lockOwner;
		Success = success;

		EnumFilesSourceUID = enumFilesSourceUID;
		EnumFilesCurrentIndex = enumFilesCurrentIndex;
	}

	virtual unsigned Body();
};

unsigned
CViewerThread::Body()
{
	CALL_STACK_MESSAGE1("CViewerThread::Body()");
	TRACE_I("Begin");

	CViewerWindow *window = NULL;

	// Some plugins (LinkInfo) rely on COM.
	bool bComInitialized = SUCCEEDED(CoInitializeEx(NULL, COINIT_APARTMENTTHREADED));

	if (bComInitialized)
	{
		window = new(std::nothrow) CViewerWindow(EnumFilesSourceUID, EnumFilesCurrentIndex);
		if (window != NULL)
		{
			if (ReturnLock)
			{
				*Lock = window->GetLock();
				*LockOwner = TRUE;
			}
			CALL_STACK_MESSAGE1("ViewerThreadBody::CreateWindowEx");
			if (!ReturnLock || *Lock != NULL)
			{
				/*if (CfgSavePosition && CfgWindowPlacement.length != 0)
				{
					SalamanderGeneral->MultiMonEnsureRectVisible(&CfgWindowPlacement.rcNormalPosition, TRUE);
					Left = CfgWindowPlacement.rcNormalPosition.left;
					Top = CfgWindowPlacement.rcNormalPosition.top;
					Width = CfgWindowPlacement.rcNormalPosition.right - CfgWindowPlacement.rcNormalPosition.left;
					Height = CfgWindowPlacement.rcNormalPosition.bottom - CfgWindowPlacement.rcNormalPosition.top;
					ShowCmd = CfgWindowPlacement.showCmd;
				}*/

				StringCchCopy(window->m_szFileName,
					COUNTOF(window->m_szFileName),
					m_szFileName);

				TCHAR szTitle[1024];
				CreateTitleForWindow(szTitle, COUNTOF(szTitle));
				
				if (window->CreateEx(AlwaysOnTop ? WS_EX_TOPMOST : 0,
					CWINDOW_CLASSNAME2,
					szTitle,
					WS_OVERLAPPEDWINDOW | WS_CLIPCHILDREN,
					Left,
					Top,
					Width,
					Height,
					NULL,
					window->m_hMenu,
					g_hInstance,
					window) != NULL)
				{
					CALL_STACK_MESSAGE1("ViewerThreadBody::ShowWindow");
					ShowWindow(window->HWindow, ShowCmd);
					SetForegroundWindow(window->HWindow);
					UpdateWindow(window->HWindow);
					*Success = TRUE;
				}
				else
				{
					if (ReturnLock && *Lock != NULL) HANDLES(CloseHandle(*Lock));
				}
			}
		}
	}

	CALL_STACK_MESSAGE1("ViewerThreadBody::SetEvent");
	BOOL openFile = *Success;
	SetEvent(Continue);    // pustime dale hl. thread, od tohoto bodu nejsou platne nasl. promenne:
	Continue = NULL;       // vymaz je zbytecny, jen pro prehlednost
	Lock = NULL;           // vymaz je zbytecny, jen pro prehlednost
	LockOwner = NULL;      // vymaz je zbytecny, jen pro prehlednost
	Success = NULL;        // vymaz je zbytecny, jen pro prehlednost

	// pokud probehlo vse bez potizi, otevreme v okne pozadovany soubor
	if (openFile)
	{
		CALL_STACK_MESSAGE1("ViewerThreadBody::OpenFile");
		window->OpenFile(Name, FALSE);

		HACCEL hAccel = LoadAccelerators(GetLangInstance(), MAKEINTRESOURCE(IDR_VIEWER));

		CALL_STACK_MESSAGE1("ViewerThreadBody::message-loop");
		// message loopa
		MSG msg;
		while (GetMessage(&msg, NULL, 0, 0))
		{
			if (!TranslateAccelerator(window->HWindow, hAccel, &msg))
			{
				if (window->m_hwndRenderer != NULL &&
					!IsDialogMessage(window->m_hwndRenderer, &msg))
				{
					TranslateMessage(&msg);
					DispatchMessage(&msg);
				}
			}
		}

		DestroyAcceleratorTable(hAccel);
	}
	
	if (window != NULL)
		delete window;

	if (bComInitialized)
	{
		CoUninitialize();
	}

	TRACE_I("End");
	return 0;
}


void CViewerThread::CreateTitleForWindow(
	__out_ecount(cchMax) PTSTR pszTitle,
	__in size_t cchMax
)
{
	PCTSTR pszPluginName = g_oTcListPlugin.GetPluginFileName();
	PCTSTR pszExt;
	size_t cchPluginName;

	pszExt = PathFindExtension(pszPluginName);
	assert(pszExt != NULL);
	cchPluginName = pszExt - pszPluginName;
	
	// use the exactly same format as Total Commander since
	// some plugins (ICLView) parse the title and sets it directly
	StringCchPrintf(pszTitle, cchMax, _T("Lister (%.*s) - [%s]"),
		cchPluginName, pszPluginName, m_szFileName);
}


////////////////////////////////////////////////////////////////////////////////

CViewerWindow::CViewerWindow(int enumFilesSourceUID, int enumFilesCurrentIndex): CWindow(ooStatic)
{
	m_hLock = NULL;
	m_szFileName[0] = 0;
	m_hwndRenderer = NULL;
	m_nPercents = -1;

	EnumFilesSourceUID = enumFilesSourceUID;
	EnumFilesCurrentIndex = enumFilesCurrentIndex;

	m_hSmallIcon = (HICON)LoadImage(g_hInstance, MAKEINTRESOURCE(IDI_VIEWER),
		IMAGE_ICON, GetSystemMetrics(SM_CXSMICON), GetSystemMetrics(SM_CYSMICON), 0);
	m_hBigIcon = (HICON)LoadImage(g_hInstance, MAKEINTRESOURCE(IDI_VIEWER),
		IMAGE_ICON, GetSystemMetrics(SM_CXICON), GetSystemMetrics(SM_CYICON), 0);

	m_hMenu = LoadMenu(GetLangInstance(), MAKEINTRESOURCE(IDR_LISTERMENU));
}


LRESULT
CViewerWindow::WindowProc(UINT uMsg, WPARAM wParam, LPARAM lParam)
{
	switch (uMsg)
	{
		case WM_CREATE:
			if (!OnCreate())
			{
				return -1;
			}
			// without setting the focus, FileInfo plugin won't work
			SetFocus(m_hwndRenderer);
			break;

		case WM_ERASEBKGND:
			return TRUE;

		case WM_DESTROY:
		{
			if (m_hwndRenderer != NULL)
			{
				DestroyRenderer();
				g_oViewerWindowQueue.Remove(HWindow);
			}

			if (m_hLock != NULL)
			{
				SetEvent(m_hLock);
				m_hLock = NULL;
			}

			if (m_hSmallIcon != NULL)
			{
				DestroyIcon(m_hSmallIcon);
				m_hSmallIcon = NULL;
			}

			if (m_hBigIcon != NULL)
			{
				DestroyIcon(m_hBigIcon);
				m_hBigIcon = NULL;
			}

			//ReleaseGraphics();
			PostQuitMessage(0);
			break;
		}

#if 0
    case WM_DROPFILES: // drag&drop open file
    {
      UINT drag;
      char path[MAX_PATH];

      drag = DragQueryFile((HDROP)wParam, 0xFFFFFFFF, NULL, 0);  // kolik souboru nam hodili
      if (drag > 0)
      {
        DragQueryFile((HDROP)wParam, 0, path, MAX_PATH);
        OpenFile(path);
      }
      DragFinish((HDROP)wParam);
      break;
    }
#endif
		case WM_NOTIFY:
		{
			NMHDR *pNmHdr = (NMHDR *)lParam;

			if (pNmHdr->hwndFrom == m_hwndRenderer)
			{
				LRESULT res;
				if (SUCCEEDED(g_oTcListPlugin.NotificationReceived(
					m_hwndRenderer, WM_NOTIFY, wParam,
					lParam, res)))
				{
					return res;
				}
			}

			break;
		}

		case WM_SIZE:
		{
			if (m_hwndRenderer != NULL)
			{
				UpdateLayout();
			}
			break;
		}

		case WM_SYSCOLORCHANGE:
		{
			// tady by se mely premapovat barvy
			TRACE_I("CViewerWindow::WindowProc - WM_SYSCOLORCHANGE");
			break;
		}

#if 0
    case WM_USER_VIEWERCFGCHNG:
    {
      // tady by se mely projevit zmeny v konfiguraci pluginu
      TRACE_I("CViewerWindow::WindowProc - config has changed");
      InvalidateRect(HWindow, NULL, TRUE);
      return 0;
    }
#endif

		case WM_ACTIVATE:
		{
			if (!LOWORD(wParam))
			{
				// hlavni okno pri prepnuti z viewru nebude delat refresh
				SalamanderGeneral->SkipOneActivateRefresh();
			}
			break;
		}

		case WM_SYSKEYDOWN:
		case WM_KEYDOWN:
		{
			/*if (wParam == VK_ESCAPE)
			{
				PostMessage(HWindow, WM_CLOSE, 0, 0);
				return 0;
			}*/
			break;
		}

		case WM_COMMAND:
		{
			int nValue = LOWORD(wParam);
			int nType = HIWORD(wParam);
			bool bHandled = false;

			if (nType == 0 || nType == 1)
			{
				// command from menubar (0) or accelerator (1)

				switch (nValue)
				{
					case ID_FILE_EXIT:
						PostMessage(HWindow, WM_CLOSE, 0, 0);
						break;

					case ID_PERCENT:
						OnGoToPercent();
						break;

					case ID_EDIT_COPYASTEXT:
						OnEditCopyAsText();
						break;

					case ID_EDIT_SELECTALL:
						OnEditSelectAll();
						break;
				}			

				bHandled = true;
			}
			else
			{
				switch (nType)
				{
					/* TC lister specific commands */

					case itm_percent:
						OnTcSetPercent(nValue);
						bHandled = true;
						break;

					case itm_fontstyle:
						assert(0);
						bHandled = true;
						break;

					case itm_wrap:
						assert(0);
						bHandled = true;
						break;

					case itm_fit:
						assert(0);
						bHandled = true;
						break;

					case itm_center:
						assert(0);
						bHandled = true;
						break;

					case itm_next:
						assert(0);
						bHandled = true;
						break;
				}
			}

			if ((HWND)lParam == m_hwndRenderer && !bHandled)
			{
				LRESULT res;
				if (SUCCEEDED(g_oTcListPlugin.NotificationReceived(
					m_hwndRenderer, WM_COMMAND, wParam,
					lParam, res)))
				{
					return res;
				}
			}
			
			break;
		}

		case WM_MEASUREITEM:
		case WM_DRAWITEM:
		{
			LRESULT res;
			if (SUCCEEDED(g_oTcListPlugin.NotificationReceived(
				m_hwndRenderer, uMsg, wParam,
				lParam, res)))
			{
				return res;
			}
			
			break;
		}

#if 0
    case WM_SYSKEYDOWN:
    case WM_KEYDOWN:
    {
      if (wParam == VK_ESCAPE) PostMessage(HWindow, WM_CLOSE, 0, 0);

      BOOL shiftPressed = (GetKeyState(VK_SHIFT) & 0x8000) != 0;
      if ((wParam == VK_F10 && shiftPressed || wParam == VK_APPS))
      {
        POINT p;
        p.x = 0;
        p.y = 0;
        ClientToScreen(Renderer.HWindow, &p);
        Renderer.OnContextMenu(&p);
        return 0;
      }

      if (wParam == VK_SPACE)
      {
        BOOL ctrlPressed = (GetKeyState(VK_CONTROL) & 0x8000) != 0;
        BOOL shiftPressed = (GetKeyState(VK_SHIFT) & 0x8000) != 0;
        BOOL altPressed = (GetKeyState(VK_MENU) & 0x8000) != 0;
        if (!ctrlPressed && !altPressed)
        {
          BOOL ok = FALSE;
          BOOL srcBusy = FALSE;
          BOOL noMoreFiles = FALSE;
          char fileName[MAX_PATH];
          fileName[0] = 0;
          if (shiftPressed)  // zastarala hot-key: pouzivat Backspace (klavesy + prikazy v menu viz PictView, menu File/Other Files)
          {
            ok = SalamanderGeneral->GetPreviousFileNameForViewer(EnumFilesSourceUID,
                                                                 &EnumFilesCurrentIndex,
                                                                 Name, FALSE, TRUE,
                                                                 fileName, &noMoreFiles,
                                                                 &srcBusy);
          }
          else
          {
            ok = SalamanderGeneral->GetNextFileNameForViewer(EnumFilesSourceUID,
                                                             &EnumFilesCurrentIndex,
                                                             Name, FALSE, TRUE, fileName,
                                                             &noMoreFiles, &srcBusy);
          }

          if (ok) OpenFile(fileName); // mame nove jmeno
          else
          {
            if (noMoreFiles) TRACE_I("Next/previous file does not exist.");
            else
            {
              if (srcBusy) TRACE_I("Connected panel or Find window is busy, please try to repeat your request later.");
              else
              {
                if (EnumFilesSourceUID == -1)
                  TRACE_I("This service is not available from archive nor file system path.");
                else
                  TRACE_I("Connected panel or Find window does not contain original list of files.");
              }
            }
          }
          return 0;
        }
      }
      break;
    }

    case WM_USER_INITMENUPOPUP:
    {
      CGUIMenuPopupAbstract *popup = (CGUIMenuPopupAbstract*)wParam;
      WORD popupID = HIWORD(lParam);
      switch (popupID)
      {
        case CML_VIEWER_FILTER:
        {
          FillMenuFilter(popup, CM_FILTER_FIRST, FILTER_COUNT);
          break;
        }
      }
      return 0;
    }

    case WM_USER_TBDROPDOWN:
    {
      if (ToolBar != NULL && ToolBar->GetHWND() == (HWND)wParam)
      {
        int index = (int)lParam;
        TLBI_ITEM_INFO tii;
        tii.Mask = TLBI_MASK_ID;
        if (!ToolBar->GetItemInfo(index, TRUE, &tii))
          return 0;

        RECT r;
        ToolBar->GetItemRect(index, r);

        switch (tii.ID)
        {
          case CM_VIEWER_FILTER:
          {
            CGUIMenuPopupAbstract *popup = SalamanderGUI->CreateMenuPopup();
            if (popup != NULL)
            {
              FillMenuFilter(popup, CM_FILTER_FIRST, FILTER_COUNT);

              // using windows popup menu
              HMENU hMenu = CreatePopupMenu();
              popup->FillMenuHandle(hMenu);
              TPMPARAMS tpm;
              tpm.cbSize = sizeof(tpm);
              tpm.rcExclude = r;
              DWORD flags = TPM_LEFTALIGN | TPM_VERTICAL;
              TrackPopupMenuEx(hMenu, flags, r.left, r.bottom, HWindow, &tpm);
              DestroyMenu(hMenu);

              // using Salamander popup menu
//               popup->Track(0, r.left, r.bottom, HWindow, &r);

              SalamanderGUI->DestroyMenuPopup(popup);
            }
            break;
          }
        }
      }
      return 0;
    }

    case WM_COMMAND:
    {
      if (LOWORD(wParam) >= CM_FILTER_FIRST && LOWORD(wParam) <= CM_FILTER_LAST)
      {
        char buff[100];
        wsprintf(buff, "%s %d", LoadStr(IDS_FILTER), LOWORD(wParam) - CM_FILTER_FIRST + 1);
        SalamanderGeneral->SalMessageBox(HWindow, buff, PluginName, MB_ICONINFORMATION | MB_OK);
        return 0;
      }

      switch (LOWORD(wParam))
      {
        case CM_VIEWER_OPEN:
        {
          char file[MAX_PATH];
          file[0] = 0;
          OPENFILENAME ofn;
          memset(&ofn, 0, sizeof(OPENFILENAME));
          ofn.lStructSize = sizeof(OPENFILENAME);
          ofn.hwndOwner = HWindow;
          char filterBuf[100];
          lstrcpyn(filterBuf, LoadStr(IDS_DMV_FILES_FILTER), 100);
          char *s = filterBuf;
          ofn.lpstrFilter = s;
          while (*s != 0)       // vytvoreni double-null terminated listu
          {
            if (*s == '|') *s = 0;
            s++;
          }
          ofn.lpstrFile = file;
          ofn.nMaxFile = MAX_PATH;
          ofn.nFilterIndex = 1;
          char curDir[MAX_PATH];
          lstrcpyn(curDir, Name, MAX_PATH);
          SalamanderGeneral->CutDirectory(curDir);
          ofn.lpstrInitialDir = curDir[0] != 0 ? curDir : NULL;
          ofn.Flags = OFN_PATHMUSTEXIST | OFN_FILEMUSTEXIST | OFN_HIDEREADONLY;

          if (SalamanderGeneral->SafeGetOpenFileName(&ofn)) OpenFile(file);
          break;
        }

        case CM_VIEWER_CUT:
        {
          SalamanderGeneral->SalMessageBox(HWindow, "TODO: Cut", PluginName, MB_ICONINFORMATION | MB_OK);
          Enablers[vwePaste] = TRUE;
          UpdateEnablers();
          break;
        }

        case CM_VIEWER_COPY:
        {
          SalamanderGeneral->SalMessageBox(HWindow, "TODO: Copy", PluginName, MB_ICONINFORMATION | MB_OK);
          Enablers[vwePaste] = TRUE;
          UpdateEnablers();
          break;
        }

        case CM_VIEWER_PASTE:
        {
          SalamanderGeneral->SalMessageBox(HWindow, "TODO: Paste", PluginName, MB_ICONINFORMATION | MB_OK);
          Enablers[vwePaste] = FALSE;  // it's OK only if it was Cut (Copy should not change it)
          UpdateEnablers();
          break;
        }

        case CM_VIEWER_EXIT:
        {
          PostMessage(HWindow, WM_CLOSE, 0, 0);
          break;
        }

        case CM_VIEWER_CFG:
        {
          OnConfiguration(HWindow);
          break;
        }

        case CM_VIEWER_ABOUT:
        {
          OnAbout(HWindow);
          break;
        }
      }
      return 0;
    }

    case WM_USER_TBGETTOOLTIP:
    {
      HWND hToolBar = (HWND)wParam;
      if (ToolBar != NULL && hToolBar == ToolBar->GetHWND())
      {
        TOOLBAR_TOOLTIP *tt = (TOOLBAR_TOOLTIP*)lParam;
        lstrcpy(tt->Buffer, LoadStr(ToolBarButtons[tt->Index].ToolTipResID));
        SalamanderGUI->PrepareToolTipText(tt->Buffer, FALSE);
      }
      return 0;
    }
#endif

	}
  
	return CWindow::WindowProc(uMsg, wParam, lParam);
}


HANDLE CViewerWindow::GetLock()
{
	if (m_hLock == NULL)
	{
		m_hLock = NOHANDLES(CreateEvent(NULL, FALSE, FALSE, NULL));
		assert(m_hLock != NULL);
	}

	return m_hLock;
}


void CViewerWindow::OpenFile(
	__in_z PCTSTR pszFileName,
	__in bool bSetLock
)
{
	if (bSetLock && m_hLock != NULL)
	{
		SetEvent(m_hLock);		
		m_hLock = NULL; // it's disk-cache's since now
	}
	StringCchCopy(m_szFileName, COUNTOF(m_szFileName), pszFileName);
	InvalidateRect(HWindow, NULL, TRUE);
}


bool CViewerWindow::CreateRenderer()
{
	HRESULT hr;

	assert(m_hwndRenderer == NULL);
	assert(g_oTcListPlugin.IsInitialized());
	
	hr = g_oTcListPlugin.CreateLister(
		&m_hwndRenderer,
		HWindow,
		m_szFileName,
		lcp_forceshow);

	if (SUCCEEDED(hr) && IsWindow(m_hwndRenderer))
	{
		UpdateLayout();
		return true;
	}

	m_hwndRenderer = NULL;
	return false;
}


void CViewerWindow::DestroyRenderer()
{
	assert(IsWindow(m_hwndRenderer));

	g_oTcListPlugin.DestroyLister(m_hwndRenderer);
	m_hwndRenderer = NULL;
}


void CViewerWindow::UpdateLayout()
{
#if 0
	if (Renderer.HWindow != NULL && HRebar != NULL && MenuBar != NULL)
	{
		RECT r;
		GetClientRect(HWindow, &r);

		RECT rebarRect;
		GetWindowRect(HRebar, &rebarRect);
		int rebarHeight = rebarRect.bottom - rebarRect.top;

		HDWP hdwp = HANDLES(BeginDeferWindowPos(2));
		if (hdwp != NULL)
		{
			// + 4: pri zvetsovani sirky okna mi nechodilo prekreslovani poslednich 4 bodu
			// v rebaru; ani po nekolika hodinach jsem nenasel pricinu; v Salamu to slape;
			// zatim to resim takto; treba si casem vzpomenu, kde je problem
			hdwp = HANDLES(DeferWindowPos(hdwp, HRebar, NULL,
				0, 0, r.right + 4, rebarHeight,
				SWP_NOACTIVATE | SWP_NOZORDER));

			hdwp = HANDLES(DeferWindowPos(hdwp, Renderer.HWindow, NULL,
				0, rebarHeight, r.right, r.bottom - rebarHeight,
				SWP_NOACTIVATE | SWP_NOZORDER));
			HANDLES(EndDeferWindowPos(hdwp));
		}
	}
#endif

	RECT rcClient;
	GetClientRect(HWindow, &rcClient);

	assert(IsWindow(m_hwndRenderer));
	
	SetWindowPos(m_hwndRenderer, NULL, rcClient.left, rcClient.top,
		rcClient.right - rcClient.left, rcClient.bottom - rcClient.top,
		SWP_NOZORDER | SWP_NOACTIVATE);
}


void CViewerWindow::OnTcSetPercent(int nPercent)
{
	TCHAR s[8];
	
	if (nPercent < 0)
	{
		nPercent = 0;
	}
	else if (nPercent > 100)
	{
		nPercent = 100;
	}

	StringCchPrintf(s, COUNTOF(s), _T("%d %%"), nPercent);
	
	MENUITEMINFO mii = {0, };
	mii.cbSize = sizeof(mii);
	mii.fMask = MIIM_STRING;
	mii.dwTypeData = s;
	
	if (m_nPercents == -1)
	{
		mii.fMask |= MIIM_ID | MIIM_FTYPE;
		mii.fType = MFT_STRING | MFT_RIGHTJUSTIFY;
		mii.wID = ID_PERCENT;
		
		InsertMenuItem(m_hMenu, INT_MAX, TRUE, &mii);
	}
	else
	{
		SetMenuItemInfo(m_hMenu, ID_PERCENT, FALSE, &mii);
	}
	
	DrawMenuBar(HWindow);

	m_nPercents = nPercent;
}


bool CViewerWindow::OnCreate()
{
	if (!CreateRenderer())
	{
		return false;
	}

	SendMessage(HWindow, WM_SETICON, ICON_SMALL, (LPARAM)m_hSmallIcon);
	SendMessage(HWindow, WM_SETICON, ICON_BIG, (LPARAM)m_hBigIcon);

	g_oViewerWindowQueue.Add(new CWindowQueueItem(HWindow));

	return true;
}


class CGoToDialog : public CDialogImpl
{
protected:
	int m_nPercents;

public:
	INT_PTR DoModal(HWND hwndParent = NULL, int nPercents = -1)
	{
		m_nPercents = nPercents;
		return CDialogImpl::DoModal(IDD_GOTO, hwndParent);
	}

	BEGIN_MSG_MAP()
		ON_WM_INITDIALOG(OnInitDialog)
		ON_COMMAND_ID(IDOK, OnOk)
		ON_COMMAND_ID(IDCANCEL, OnCancel)
	END_MSG_MAP()

	BOOL OnInitDialog(HWND hwndCtl)
	{
		SalamanderGeneral->MultiMonCenterWindow(
			m_hWnd,
			GetParent(m_hWnd),
			TRUE);

		if (m_nPercents >= 0)
		{
			SetDlgItemInt(m_hWnd, IDC_EDIT, m_nPercents, TRUE);
		}

		return TRUE;
	}

	void OnOk(UINT uCode, int nId, HWND hwndCtl)
	{
		BOOL bTranslated;

		m_nPercents = GetDlgItemInt(m_hWnd, IDC_EDIT, &bTranslated, TRUE);
		if (!bTranslated || m_nPercents < 0 || m_nPercents > 100)
		{
			SetFocus(GetDlgItem(IDC_EDIT));
			SendDlgItemMessage(IDC_EDIT, EM_HIDEBALLOONTIP);
			SendDlgItemMessage(IDC_EDIT, EM_SETSEL, 0, -1);
			MessageBeep(MB_ICONERROR);
			return;
		}
		
		EndDialog(nId);
	}

	void OnCancel(UINT uCode, int nId, HWND hwndCtl)
	{
		EndDialog(nId);
	}

	int GetPercents() const
	{
		return m_nPercents;
	}
};


void CViewerWindow::OnGoToPercent()
{
	CGoToDialog dlg;
	int nNewPos;

	if (dlg.DoModal(HWindow, m_nPercents) != IDOK)
	{
		return;
	}

	nNewPos = dlg.GetPercents();
	if (nNewPos >= 0 && nNewPos <= 100)
	{
		if (SUCCEEDED(g_oTcListPlugin.SendCommand(
			m_hwndRenderer, lc_setpercent, nNewPos)))
		{

		}
	}
}


void CViewerWindow::OnEditCopyAsText()
{
	g_oTcListPlugin.SendCommand(m_hwndRenderer, lc_copy, 0);
}


void CViewerWindow::OnEditSelectAll()
{
	g_oTcListPlugin.SendCommand(m_hwndRenderer, lc_selectall, 0);
}


////////////////////////////////////////////////////////////////////////////////


CPluginInterfaceForViewer::CPluginInterfaceForViewer()
{
	m_detectVmState = DetectNotTried;
}


CPluginInterfaceForViewer::~CPluginInterfaceForViewer()
{

}


BOOL WINAPI CPluginInterfaceForViewer::ViewFile(
	const char *name,
	int left,
	int top,
	int width,
	int height,
	UINT showCmd,
	BOOL alwaysOnTop,
	BOOL returnLock,
	HANDLE *lock,
	BOOL *lockOwner,
	CSalamanderPluginViewerData *viewerData,
	int enumFilesSourceUID,
	int enumFilesCurrentIndex
)
{
	HANDLE contEvent = HANDLES(CreateEvent(NULL, FALSE, FALSE, NULL));
	if (contEvent == NULL)
	{
		TRACE_E("Unable to create Continue event.");
		return FALSE;
	}

	// 'viewerData' se v DemoView nepouzivaji, jinak by bylo potreba predat hodnoty (ne odkazem)
	// do threadu vieweru...
	BOOL success = FALSE;
	CViewerThread *t = new CViewerThread(name, left, top, width, height,
		showCmd, alwaysOnTop, returnLock, lock,
		lockOwner, contEvent, &success,
		enumFilesSourceUID, enumFilesCurrentIndex);
	if (t != NULL)
	{
		if (t->Create(g_oThreadQueue) != NULL) // thread se spustil
		{
			t = NULL;   // zbytecne nulovani, jen pro poradek (ukazatel uz muze byt dealokovany)
			WaitForSingleObject(contEvent, INFINITE); // pockame, az thread zpracuje predana data a vrati vysledky
		}
		else
			delete t; // pri chybe je potreba dealokovat objekt threadu
	}
	HANDLES(CloseHandle(contEvent));
	return success;
}


BOOL WINAPI CPluginInterfaceForViewer::CanViewFile(const char *name)
{
	BOOL bCanView = TRUE;

	CheckDetectString();
	
	if (m_detectVmState == DetectOk)
	{
		DetectFunctionTable functions;

		if (functions.Open(name))
		{
			DetectString::VirtualMachine vm;
			vm.SetFunctionTable(&functions);
			if (vm.Execute(m_detectByteCode))
			{
				DetectString::StackSlot result;
				if (vm.GetResult(result) && result.type == DetectString::SlotNumber)
				{
					bCanView = !!result.n;
				}
				else
				{
					assert(0);
					TRACE_E("Execution of the detect string bytecode failed.");
				}
			}
			else
			{
				assert(0);
				TRACE_E("Execution of the detect string bytecode failed.");
			}

			functions.Close();
		}
		else
		{
			TRACE_E("Failed to open file " << name << "for the detect string virtual machine.");
		}
	}

	return bCanView;
}


void CPluginInterfaceForViewer::CheckDetectString()
{
	if (m_detectVmState != DetectNotTried)
	{
		return;
	}

	m_detectByteCode.Clear();

	if (!g_oTcListPlugin.HasDetectStringCapability())
	{
		TRACE_I("The TC plugin does not provide a detect string.");
		m_detectVmState = DetectNotAvail;
		return;
	}

	TCHAR szDetect[2048] = {0, };
	if (!SUCCEEDED(g_oTcListPlugin.GetDetectString(szDetect, COUNTOF(szDetect))))
	{
		assert(0);
		TRACE_E("Failed to retrieve a detect string.");
		m_detectVmState = DetectAddonError;
		return;
	}

	if (szDetect[0] == TEXT('\0'))
	{
		assert(0);
		TRACE_E("The detect string is empty.");
		m_detectVmState = DetectEmpty;
		return;
	}

	TRACE_I("Obtained detect string \"" << szDetect << "\".");

	DetectString::Lexan lexan(szDetect);
	DetectString::FrontEnd frontend(lexan);
	DetectFunctionTable functions;

	frontend.SetFunctionLookupTable(&functions);

	if (!frontend.Parse())
	{
		assert(0);
		TRACE_E("Failed to parse detect string \"" << szDetect << "\".");
		m_detectVmState = DetectParseError;
		return;
	}

	if (!frontend.Compile(m_detectByteCode))
	{
		assert(0);
		TRACE_E("Failed to compile detect string \"" << szDetect << "\".");
		m_detectVmState = DetectCompileError;
		return;
	}

	m_detectVmState = DetectOk;
}
