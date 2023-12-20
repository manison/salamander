#include "precomp.h"
#include "resource.h"
#include "salplug.h"
#include "tcfs.h"
#include "globals.h"
#include "utils.h"


CPluginFSInterfaceAbstract * WINAPI
CPluginInterfaceForFS::OpenFS(const char *fsName, int fsNameIndex)
{

	// tady by se mel podle 'fsNameIndex' vytvaret pokazde jiny objekt FS...

	// v 'fsName' je videt, jak uzivatel napsal jmeno FS ("Ftp", "ftp", "FTP",
	// atd. - porad jde o jedno jmeno FS)

	++m_cActiveFS;
	return new CPluginFSInterface;
}


void WINAPI
CPluginInterfaceForFS::CloseFS(CPluginFSInterfaceAbstract *pluginFS)
{
	--m_cActiveFS;

	// aby se volal spravny destruktor
	CPluginFSInterface *fs = (CPluginFSInterface *)pluginFS;

	if (fs != NULL) {
		g_oTcFsPlugin.DisconnectIfNeeded(NULL);
		delete fs;
	}
}


void WINAPI
CPluginInterfaceForFS::ExecuteChangeDriveMenuItem(int panel)
{
	CALL_STACK_MESSAGE2("CPluginInterfaceForFS::ExecuteChangeDriveMenuItem(%d)", panel);
	
	BOOL changeRes;
	int failReason;

	changeRes = SalamanderGeneral->ChangePanelPathToPluginFS(
		panel,
		g_szAssignedFSName,
		TEXT(""),
		&failReason);
}


BOOL WINAPI
CPluginInterfaceForFS::ChangeDriveMenuItemContextMenu(
	HWND parent,
	int panel,
	int x,
	int y,
	CPluginFSInterfaceAbstract *pluginFS,
	const char *pluginFSName,
	int pluginFSNameIndex,
	BOOL isDetachedFS,
	BOOL &refreshMenu,
	BOOL &closeMenu,
	int &postCmd,
	void *&postCmdParam
)
{
	CALL_STACK_MESSAGE7("CPluginInterfaceForFS::ChangeDriveMenuItemContextMenu(, %d, %d, %d, , %s, %d, %d, , , ,)",
		panel, x, y, pluginFSName, pluginFSNameIndex, isDetachedFS);

	return FALSE;  // cancel nebo chyba menu
}


void WINAPI
CPluginInterfaceForFS::ExecuteChangeDrivePostCommand(
	int panel,
	int postCmd,
	void *postCmdParam
)
{
	CALL_STACK_MESSAGE3("CPluginInterfaceForFS::ExecuteChangeDrivePostCommand(%d, %d,)", panel, postCmd);
}


BOOL WINAPI
CPluginInterfaceForFS::DisconnectFS(
	HWND parent,
	BOOL isInPanel,
	int panel,
	CPluginFSInterfaceAbstract *pluginFS,
	const char *pluginFSName,
	int pluginFSNameIndex
)
{
	CALL_STACK_MESSAGE5("CPluginInterfaceForFS::DisconnectFS(, %d, %d, , %s, %d)",
		isInPanel, panel, pluginFSName, pluginFSNameIndex);
	
	// potlacime zbytecne dotazy (user dal prikaz pro disconnect, jen ho provedeme)
	((CPluginFSInterface *)pluginFS)->CalledFromDisconnectDialog();
	BOOL ret = FALSE;
	if (isInPanel)
	{
		SalamanderGeneral->DisconnectFSFromPanel(parent, panel);
		ret = SalamanderGeneral->GetPanelPluginFS(panel) != pluginFS;
	}
	else
	{
		ret = SalamanderGeneral->CloseDetachedFS(parent, pluginFS);
	}
	
	if (!ret) {
		// vypneme potlaceni zbytecnych dotazu
		((CPluginFSInterface *)pluginFS)->ResetCalledFromDisconnectDialog();
	}
	
	return ret;
}


void WINAPI
CPluginInterfaceForFS::ExecuteOnFS(
	int panel,
	CPluginFSInterfaceAbstract *pluginFS,
	const char *pluginFSName,
	int pluginFSNameIndex,
	CFileData &file,
	int isDir
)
{
	TCHAR szNewPath[MAX_PATH];
	HRESULT hr;
	CPluginFSInterface *fs = (CPluginFSInterface *)pluginFS;

	StringCchCopy(szNewPath, COUNTOF(szNewPath), fs->GetPath());
	
	if (isDir) {
		// subdirectory or up-dir				
		if (isDir == 2) {
			// up-dir
			LPTSTR pszCutDir = NULL;
			
			// cut of last directory component
			if (SalamanderGeneral->CutDirectory(szNewPath, &pszCutDir)) {
				// change panel path
				fs = NULL;  // after ChangePanelPathToXXX may be invalid
				SalamanderGeneral->ChangePanelPathToPluginFS(
					panel,
					pluginFSName,
					szNewPath,
					NULL,
					-1,
					pszCutDir);
			}
		} else {
			// subdirectory
			
			// zaloha udaju pro TopIndexMem (backupPath + topIndex)
			/*char backupPath[MAX_PATH];
			strcpy(backupPath, newPath);
			int topIndex = SalamanderGeneral->GetPanelTopIndex(panel);*/

			if (SalamanderGeneral->SalPathAppend(
				szNewPath,
				file.Name,
				COUNTOF(szNewPath)))
			{
				// change panel path
				fs = NULL;  // after ChangePanelPathToXXX may be invalid
				if (SalamanderGeneral->ChangePanelPathToPluginFS(
					panel,
					pluginFSName,
					szNewPath))
				{
					/*fs = (CPluginFSInterface *)SalamanderGeneral->GetPanelPluginFS(panel);  // pro pripad zmeny FS v panelu musime vytahnout aktualni objekt
					if (fs != NULL && fs == pluginFS)  // pokud jde o puvodni FS
						fs->TopIndexMem.Push(backupPath, topIndex); // zapamatujeme top-index pro navrat*/
				}
			}
		}
	} else {
		// it's a file
		
		SalamanderGeneral->SetUserWorkedOnPanelPath(panel);

		SalamanderGeneral->SalPathAddBackslash(szNewPath, COUNTOF(szNewPath));
		StringCchCat(szNewPath, COUNTOF(szNewPath), file.Name);
		
		hr = g_oTcFsPlugin.ExecuteFile(
			SalamanderGeneral->GetMainWindowHWND(),
			szNewPath,
			"open");
		
		if (hr == S_OK) {
			// great - plugin succesfully executed the file itself
		} else if (hr == TC_S_EXEC_SYMLINK) {
			// change path in panel to link returned by plugin
			fs = NULL;  // after ChangePanelPathToXXX may be invalid
			if (SalamanderGeneral->ChangePanelPathToPluginFS(
				panel,
				pluginFSName,
				szNewPath))
			{
			
			}
		} else if (hr == TC_S_EXEC_YOURSELF) {
			// TODO: download file and execute it locally
			//NotImplementedMsgBox(_T("ExecuteOnFS(): TC_S_EXEC_YOURSELF"));

			if (PathIsExeA(file.Name)) {
				// warn about running downloaded executables
				TCHAR szFormat[256];
				TCHAR szMessage[512];
				TCHAR szBtnNames[256];
				MSGBOXEX_PARAMS msgparms;

				LoadString(GetLangInstance(), IDS_RUNEXEQUESTION, szFormat, COUNTOF(szFormat));
				StringCchPrintf(szMessage, COUNTOF(szMessage), szFormat, file.Name);
				LoadString(GetLangInstance(), IDS_RUNEXEBUTTONS, szBtnNames, COUNTOF(szBtnNames));

				memset(&msgparms, 0, sizeof(MSGBOXEX_PARAMS));
				msgparms.HParent = SalamanderGeneral->GetMsgBoxParent();
				msgparms.Text = szMessage;
				msgparms.Caption = GetMsgBoxCaption();
				msgparms.Flags = MB_ICONWARNING | MB_YESNO |
					MB_DEFBUTTON2 | MSGBOXEX_ESCAPEENABLED;
				msgparms.AliasBtnNames = szBtnNames;
				
				if (SalamanderGeneral->SalMessageBoxEx(&msgparms) != IDYES)
				{
					return;
				}
			}

			TCHAR szLocalPath[MAX_PATH];
			hr = fs->SafeTcGetSingleFileToCache(szNewPath, szLocalPath,
				COUNTOF(szLocalPath), FS_COPYFLAGS_OVERWRITE,
				file);

			if (SUCCEEDED(hr)) {
				LPTSTR pszFileNamePart = _tcsrchr(szLocalPath, TEXT('\\'));
				if (pszFileNamePart) {
					*pszFileNamePart = TEXT('\0');
					++pszFileNamePart;
					SalamanderGeneral->ExecuteAssociation(
						SalamanderGeneral->GetMainWindowHWND(),
						szLocalPath,
						pszFileNamePart);
				} else {
					assert(0);
				}
			}
		} else {
			// error
		}

		// Some plugins modifies panel content during execution of an item
		// (e.g. DeliciousPosts - 'Add Account' item adds a new folder after
		// executing)
		SalamanderGeneral->PostRefreshPanelFS(pluginFS, TRUE);
	}
}
