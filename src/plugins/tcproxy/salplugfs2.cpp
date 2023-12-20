#include "precomp.h"
#include "resource.h"
#include "salplug.h"
#include "tcfs.h"
#include "globals.h"
#include "utils.h"
#include "shim.h"


extern CShimManager g_oShimMgr;


CPluginFSInterface::CPluginFSInterface()
{
	m_szPath[0] = TEXT('\\');
	m_szPath[1] = TEXT('\0');

	m_bPathError = false;
	m_bFatalError = false;
	m_bCalledFromDisconnectDialog = false;
	m_bTraverseFailed = false;

	TCHAR szName[MAX_PATH];
	g_oTcFsPlugin.GetRootName(szName, COUNTOF(szName));
	m_oLogWindow.Initialize(szName);

	g_oTcFsPlugin.AssignEvents(this);
}


CPluginFSInterface::~CPluginFSInterface()
{
	g_oTcFsPlugin.AssignEvents(NULL);
}


void WINAPI
CPluginFSInterface::ReleaseObject(HWND parent)
{
}


BOOL WINAPI
CPluginFSInterface::GetRootPath(char *userPart)
{
	userPart[0] = TEXT('\\');
	userPart[1] = TEXT('\0');
	return TRUE;
}

BOOL WINAPI
CPluginFSInterface::GetCurrentPath(char *userPart)
{
	StringCchCopy(userPart, MAX_PATH, m_szPath);
	return TRUE;
}


BOOL WINAPI
CPluginFSInterface::GetFullName(CFileData &file, int isDir, char *buf, int bufSize)
{
	StringCchCopy(buf, bufSize, m_szPath); // pokud se nevejde cesta, jmeno se urcite take nevejde (ohlasi chybu)
	if (isDir == 2)
		return SalamanderGeneral->CutDirectory(buf, NULL);  // up-dir
	else
		return SalamanderGeneral->SalPathAppend(buf, file.Name, bufSize);
}


BOOL WINAPI
CPluginFSInterface::GetFullFSPath(
	HWND parent,
	const char *fsName,
	char *path,
	int pathSize,
	BOOL &success
)
{
	CALL_STACK_MESSAGE4("CPluginFSInterface::GetFullFSPath(, %s, %s, %d, )", fsName, path, pathSize);
	
	if (m_szPath[0] == 0)
		return FALSE;  // preklad neni mozny, at si chybu ohlasi sam Salamander

	char root[MAX_PATH];
	int rootLen = SalamanderGeneral->GetRootPath(root, m_szPath);
	if (*path != '\\') strcpy_s(root, sizeof(root), m_szPath);  // cesty typu "path" prebiraji akt. cestu na FS
	// symboly "..", "." v ceste klidne nechame, odstrani se pozdeji; zaroven nebudeme
	// zjistovat platnost cesty ani jeji syntaxi
	success = SalamanderGeneral->SalPathAppend(root, path, MAX_PATH);
	if (success && (int)strlen(root) < rootLen)   // kratsi nez root neni mozne (to by byla opet rel. cesta)
	{
		success = SalamanderGeneral->SalPathAddBackslash(root, MAX_PATH);
	}
	if (success) success = (int)(strlen(root) + strlen(fsName) + 1) < pathSize; // vejde se?
	if (success) sprintf_s(path, pathSize, "%s:%s", fsName, root);
	else
	{
		SalamanderGeneral->SalMessageBox(parent, "Unable to finish operation because of too long path.",
			"TCFS Error", MB_OK | MB_ICONEXCLAMATION);
	}
	return TRUE;
}


BOOL WINAPI
CPluginFSInterface::IsCurrentPath(
	int currentFSNameIndex,
	int fsNameIndex,
	const char *userPart
)
{
	return currentFSNameIndex == fsNameIndex &&
		SalamanderGeneral->IsTheSamePath(m_szPath, userPart);
}


BOOL WINAPI
CPluginFSInterface::IsOurPath(
	int currentFSNameIndex,
	int fsNameIndex,
	const char *userPart
)
{   
	//return m_szPath[0] == 0 || SalamanderGeneral->HasTheSameRootPath(m_szPath, userPart);
	return TRUE;
}


BOOL WINAPI
CPluginFSInterface::ChangePath(
	int currentFSNameIndex,
	char *fsName,
	int fsNameIndex,
	const char *userPart,
	char *cutFileName,
	BOOL *pathWasCut,
	BOOL forceRefresh,
	int mode
)
{
	char szPath[MAX_PATH];
	//int err;

	CALL_STACK_MESSAGE4("CPluginFSInterface::ChangePath(, , , %s, , , %d, %d)", userPart, forceRefresh, mode);

	if (mode != 3 && (pathWasCut != NULL || cutFileName != NULL)) {
		TRACE_E("Incorrect value of 'mode' in CPluginFSInterface::ChangePath().");
		mode = 3;
	}

	if (pathWasCut != NULL)
		*pathWasCut = FALSE;
	
	if (cutFileName != NULL)
		*cutFileName = TEXT('\0');
	
	if (m_bFatalError) {
		m_bFatalError = FALSE;
		return FALSE;  // ListCurrentPath selhala kvuli pameti, fatal error
	}

	if (m_bPathError) {
		if (userPart == NULL || userPart[0] == '\0' || (userPart[0] == '\\' && userPart[1] == '\0'))
		{
			// Doslo k chybe pri listovani rootu, uz nemam kam bych
			// vylezl vyse, vzdavam to. Pokud bych to nevzdal a pustil
			// root do ListCurrentPath, tam by doslo zase k chybe
			// a cele by se to zacyklilo.
			TCHAR szMessage[128];
			LoadString(GetLangInstance(), IDS_ROOTDIRLISTFAIL,
				szMessage, COUNTOF(szMessage));

			SalamanderGeneral->SalMessageBox(
				SalamanderGeneral->GetMsgBoxParent(), szMessage,
				GetMsgBoxCaption(),
				MB_OK | MB_ICONERROR);

			return FALSE;
		}

		m_oLogWindow.Show(CLogWindow::ReasonError);

		m_szPath[0] = TEXT('\\');
		m_szPath[1] = TEXT('\0');
		m_bPathError = FALSE;
		return TRUE;
	}
	
	szPath[0] = TEXT('\0');
	if (userPart[0] == TEXT('\0')) {
		_tcscpy_s(m_szPath, COUNTOF(m_szPath), TEXT("\\"));
		return TRUE;
	} else {
		if (userPart[0] != TEXT('\\')) {
			szPath[0] = TEXT('\\');
			szPath[1] = TEXT('\0');
		}
		StringCchCat(szPath, COUNTOF(szPath), userPart);
	}

	SalamanderGeneral->SalUpdateDefaultDir(TRUE);

	StringCchCopy(m_szPath, COUNTOF(m_szPath), szPath);
	return TRUE;
}


BOOL WINAPI
CPluginFSInterface::ListCurrentPath(
	CSalamanderDirectoryAbstract *dir,
	CPluginDataInterfaceAbstract *&pluginData,
	int &iconsType,
	BOOL forceRefresh
)
{
	CALL_STACK_MESSAGE1("CPluginFSInterface::ListCurrentPath(, , ,)");
	
	CFileData file;
	HRESULT hr;
	HANDLE hFind;
	WIN32_FIND_DATA wfd;
	BOOL res = TRUE;
	bool bIsRoot;

	bIsRoot = (_tcscmp(m_szPath, TEXT("\\")) == 0);

	pluginData = new CPluginFSDataInterface(m_szPath);
	if (pluginData == NULL) {
		TRACE_E("Low memory");
		m_bFatalError = true;
		return FALSE;
	}
	iconsType = pitFromPlugin;

	bool bOldEnableProgress = g_oTcFsPlugin.EnableProgress(false);
	g_oTcFsPlugin.StatusInfo(m_szPath, FS_STATUS_START, FS_STATUS_OP_LIST);

	{
		TCHAR szListingFmt[64];
		TCHAR szName[64];
		TCHAR szListing[128];
		LoadString(GetLangInstance(), IDS_LISTING, szListingFmt, COUNTOF(szListingFmt));
		g_oTcFsPlugin.GetRootName(szName, COUNTOF(szName));
		StringCchPrintf(szListing, COUNTOF(szListing), szListingFmt, szName);
		EnableWindow(SalamanderGeneral->GetMainWindowHWND(), FALSE);
		SalamanderGeneral->CreateSafeWaitWindow(
			szListing,
			NULL,	// caption
			500,	// delay
			FALSE, //TRUE,	// close button
			SalamanderGeneral->GetMainWindowHWND());
	}

// http://forum.altap.cz/viewtopic.php?f=14&t=2508
#if 0
	DWORD dwValidMask = VALID_DATA_EXTENSION |
		VALID_DATA_SIZE |
		VALID_DATA_TYPE | 
		VALID_DATA_ATTRIBUTES |
		VALID_DATA_HIDDEN |
		VALID_DATA_ISLINK |
		VALID_DATA_ISOFFLINE |
		VALID_DATA_PL_DATE |
		VALID_DATA_PL_TIME;

	dir->SetValidData(dwValidMask);
#endif
	
	hr = g_oTcFsPlugin.FindFirst(&hFind, m_szPath, &wfd);
	if (SUCCEEDED(hr)) {
		// for some plugins, NULL is valid find handle!
		assert(/*hFind != NULL &&*/ hFind != INVALID_HANDLE_VALUE);
		
		do {
			WinFindDataToSalFileData(file, wfd);
					
			if (wfd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)
				res = dir->AddDir(NULL, file, NULL);
			else
				res = dir->AddFile(NULL, file, NULL);	
			
			if (!res) {
				FreeSalFileData(file);
				break;
			}
			
			hr = g_oTcFsPlugin.FindNext(hFind, &wfd);
		} while (SUCCEEDED(hr));
		
		// The TC SDK documentation says about FsFindClose()
		// return value:
		// "Currently unused, should return 0."
		// Although majority of the plugins return zero
		// on success, some (e.g. RamCopy) return TRUE (non-zero).
		// For now, we assume that FsFindClose() always succeeds
		// and ignore the return value.
		g_oTcFsPlugin.FindClose(hFind);
	} else {
		// 'no more files' is not an actual error
		m_bPathError = (hr != HRESULT_FROM_WIN32(ERROR_NO_MORE_FILES));

		if (m_bPathError)
		{
			MessageBeep(MB_ICONERROR);
		}
	}

	g_oTcFsPlugin.StatusInfo(m_szPath, FS_STATUS_END, FS_STATUS_OP_LIST);
	// close the progress window that the TC plugin may have opened
	//g_oTcFsPlugin.CloseProgress();
	g_oTcFsPlugin.EnableProgress(bOldEnableProgress);

	res = SUCCEEDED(hr) || hr == HRESULT_FROM_WIN32(ERROR_NO_MORE_FILES);
	
	if (res) {
		if (!bIsRoot) {
			// add up dir if it wasn't already added
			file.Name = SalamanderGeneral->DupStr("..");
			file.NameLen = 2;
			file.Ext = file.Name + file.NameLen;
			file.Attr = FILE_ATTRIBUTE_DIRECTORY;
			file.Hidden = file.IsLink = file.IsOffline = 0;
			file.Size = CQuadWord(0, 0);
			file.DosName = NULL;
			file.PluginData = 0;
			res = dir->AddDir(NULL, file, NULL);
			if (!res) {
				FreeSalFileData(file);
			}
		}
	}

	EnableWindow(SalamanderGeneral->GetMainWindowHWND(), TRUE);
	SalamanderGeneral->DestroySafeWaitWindow();
	
	if (!res) {
		dir->Clear(pluginData);
		delete pluginData;
		pluginData = NULL;
	}

	return res;
}


BOOL WINAPI
CPluginFSInterface::TryCloseOrDetach(
	BOOL forceClose,
	BOOL canDetach,
	BOOL &detach,
	int reason
)
{
	CALL_STACK_MESSAGE5("CPluginFSInterface::TryCloseOrDetach(%d, %d, %d, %d)", forceClose, canDetach, detach, reason);

	if (m_bCalledFromDisconnectDialog) {
		detach = FALSE;  // kazdopadne FS chceme "zavrit"
		return TRUE;
	}

	return TRUE;
}


void WINAPI
CPluginFSInterface::Event(int event, DWORD param)
{
	
}

DWORD WINAPI
CPluginFSInterface::GetSupportedServices()
{
	DWORD dwServices;

	dwServices = FS_SERVICE_GETFSICON |
		     FS_SERVICE_GETNEXTDIRLINEHOTPATH |
		     FS_SERVICE_SHOWPROPERTIES |
		     FS_SERVICE_CONTEXTMENU |
		     //FS_SERVICE_GETCHANGEDRIVEORDISCONNECTITEM |
		     0;
	
	if (g_oTcFsPlugin.HasGetFileCapability())
	{
		dwServices |= (FS_SERVICE_VIEWFILE |
			       FS_SERVICE_COPYFROMFS |
			       FS_SERVICE_MOVEFROMFS);
	}

	if (g_oTcFsPlugin.HasPutFileCapability())
	{
		dwServices |= (FS_SERVICE_COPYFROMDISKTOFS |
			       FS_SERVICE_MOVEFROMDISKTOFS);
	}

	if (g_oTcFsPlugin.HasMkDirCapability())
	{
		dwServices |= FS_SERVICE_CREATEDIR;
	}

	if (g_oTcFsPlugin.HasDeleteFileCapability())
	{
		dwServices |= FS_SERVICE_DELETE;
	}

	return dwServices;
	
	/*return FS_SERVICE_CONTEXTMENU |
		FS_SERVICE_SHOWPROPERTIES |
		FS_SERVICE_CHANGEATTRS |
		FS_SERVICE_COPYFROMDISKTOFS |
		FS_SERVICE_MOVEFROMDISKTOFS |
		FS_SERVICE_MOVEFROMFS |
		FS_SERVICE_COPYFROMFS |
		FS_SERVICE_DELETE |
		FS_SERVICE_VIEWFILE |
		FS_SERVICE_CREATEDIR |
		FS_SERVICE_ACCEPTSCHANGENOTIF |
		FS_SERVICE_QUICKRENAME |
		FS_SERVICE_COMMANDLINE |
		FS_SERVICE_SHOWINFO |
		FS_SERVICE_GETFREESPACE |
		FS_SERVICE_GETFSICON |
		FS_SERVICE_GETNEXTDIRLINEHOTPATH |
		FS_SERVICE_GETCHANGEDRIVEORDISCONNECTITEM |
		FS_SERVICE_GETPATHFORMAINWNDTITLE;*/
}


BOOL WINAPI
CPluginFSInterface::GetChangeDriveOrDisconnectItem(
	const char *fsName,
	char *&title,
	HICON &icon,
	BOOL &destroyIcon
)
{	
	TCHAR szFileMenu[MAX_PATH];
	
	szFileMenu[0] = TEXT('\t');
	szFileMenu[1] = TEXT('\0');
	g_oTcFsPlugin.GetRootName(&szFileMenu[1], COUNTOF(szFileMenu) - 1);
	
	title = SalamanderGeneral->DupStr(szFileMenu);
	
	icon = GetFSIcon(destroyIcon);
	return TRUE;
}


HICON WINAPI
CPluginFSInterface::GetFSIcon(BOOL &destroyIcon)
{
	HICON hIco;
	UINT cIco;

	cIco = ExtractIconEx(g_oTcFsPlugin.GetPluginPath(), 0, NULL, &hIco, 1);

	destroyIcon = TRUE;
	return hIco;
}


void WINAPI
CPluginFSInterface::GetDropEffect(
	const char *srcFSPath,
	const char *tgtFSPath,
	DWORD allowedEffects,
	DWORD keyState,
	DWORD *dropEffect
)
{

}


void WINAPI
CPluginFSInterface::GetFSFreeSpace(CQuadWord *retValue)
{
	*retValue = CQuadWord(-1, -1);
}


BOOL WINAPI
CPluginFSInterface::GetNextDirectoryLineHotPath(
	const char *text,
	int pathLen,
	int &offset
)
{
	LPCTSTR s = text + offset;
	assert(pathLen >= 0);
	LPCTSTR smax = text + pathLen;

	while (s < smax) {
		if (*s == '\\') {
			offset = (int)(intptr_t)(s - text);
			return TRUE;
		}
		++s;
	}

	return FALSE;
}


void WINAPI
CPluginFSInterface::ShowInfoDialog(const char *fsName, HWND parent)
{

}


BOOL WINAPI
CPluginFSInterface::ExecuteCommandLine(
	HWND parent,
	char *command,
	int &selFrom,
	int &selTo
)
{
	return FALSE;
}


BOOL WINAPI
CPluginFSInterface::QuickRename(
	const char *fsName,
	int mode,
	HWND parent,
	CFileData &file,
	BOOL isDir,
	char *newName, 
	BOOL &cancel
)
{
	return FALSE;
}


void WINAPI
CPluginFSInterface::AcceptChangeOnPathNotification(
	const char *fsName,
	const char *path,
	BOOL includingSubdirs
)
{

}


BOOL WINAPI
CPluginFSInterface::CreateDir(
	const char *fsName,
	int mode,
	HWND parent,
	char *newName,
	BOOL &cancel
)
{
	CALL_STACK_MESSAGE3("CPluginFSInterface::CreateDir(, %d, , %s, )", mode, newName);
	
	cancel = FALSE;
	
	if (mode == 1) {
		// request standard dialog
		return FALSE;
	}

	if (mode != 2) {
		// unexpected mode
		assert(0);
		return FALSE;
	}
	
	// mode == 2
	SalamanderGeneral->SalUpdateDefaultDir(TRUE);

	HRESULT hr;

	//TCHAR buf[MAX_PATH];
	int type;
	BOOL isDir;
	LPTSTR secondPart;
	TCHAR nextFocus[MAX_PATH];
	int error;
	int errTextID;
	nextFocus[0] = 0;
	if (!SalamanderGeneral->SalParsePath(parent, newName, type, isDir,
		secondPart, GetMsgBoxCaption(), nextFocus, FALSE, NULL, NULL,
		&error, 2 * MAX_PATH))
	{
		if (error == SPP_EMPTYPATHNOTALLOWED) {
			// empty string -> cancel the operation
			cancel = TRUE;
			return TRUE;    // the return value does not matter
		} else if (error == SPP_INCOMLETEPATH) {
			// relative FS path
			if (!SalamanderGeneral->SalGetFullName(newName,
				&errTextID, m_szPath, nextFocus))
			{
				assert(0);
				return FALSE;
			}
			secondPart = newName;
			type = PATH_TYPE_FS;
		} else {
			assert(0);
			return FALSE;
		}

		if (type != PATH_TYPE_FS) {
			TCHAR szMessage[128];
			LoadString(GetLangInstance(), IDS_MKDIRINVALIDPATHTYPE,
				szMessage, COUNTOF(szMessage));

			SalamanderGeneral->SalMessageBox(
				parent, szMessage, GetMsgBoxCaption(),
				MB_OK | MB_ICONWARNING);
			
			return FALSE;  // error -> show std. dialog again
		}

		size_t fsNameLen = _tcslen(fsName);
		size_t secondPartLen = _tcslen(secondPart);

		if (fsNameLen + 1 + secondPartLen + 1 > MAX_PATH)
		{
			// path too long
			return FALSE;
		}

		memmove(newName + fsNameLen + 1, secondPart, (secondPartLen + 1) * sizeof(TCHAR));
		memcpy(newName, fsName, fsNameLen * sizeof(TCHAR));
		newName[fsNameLen] = _T(':');
		secondPart += fsNameLen + 1;
	}

	if ((secondPart - newName) - 1 != (int)_tcslen(fsName) ||
		SalamanderGeneral->StrNICmp(newName, fsName,
			(int)(intptr_t)(secondPart - newName) - 1) != 0)
	{  
		TCHAR szMessage[128];
		LoadString(GetLangInstance(), IDS_MKDIRINVALIDFS,
			szMessage, COUNTOF(szMessage));
		
		// not our path
		SalamanderGeneral->SalMessageBox(
			parent, szMessage, GetMsgBoxCaption(),
			MB_OK | MB_ICONWARNING);
		
		return FALSE;   // error -> show std. dialog again
	}
	
	hr = g_oTcFsPlugin.MkDir(secondPart);

	if (SUCCEEDED(hr)) {
		SalamanderGeneral->PostRefreshPanelFS(this, TRUE);
	} else {
		TCHAR szMessage[128];
		LoadString(GetLangInstance(), IDS_MKDIRFAIL, szMessage, COUNTOF(szMessage));
		
		SalamanderGeneral->SalMessageBox(parent, szMessage,
			GetMsgBoxCaption(), MB_ICONERROR|MB_OK);

		return FALSE;
	}
	
	return TRUE;
}

void WINAPI
CPluginFSInterface::ViewFile(
	const char *fsName,
	HWND parent,
	CSalamanderForViewFileOnFSAbstract *salamander,
	CFileData &file
)
{
	CALL_STACK_MESSAGE2("CPluginFSInterface::ViewFile(, , , %s)", file.Name);
	
	// sestavime unikatni jmeno souboru pro disk-cache (standardni salamanderovsky format cesty)
	char uniqueFileName[MAX_PATH];
	char nameInCache[MAX_PATH];
	char pluginPath[MAX_PATH];
	StringCchCopy(uniqueFileName, COUNTOF(uniqueFileName), fsName);
	StringCchCat(uniqueFileName, COUNTOF(uniqueFileName), ":");
	StringCchCat(uniqueFileName, COUNTOF(uniqueFileName), m_szPath);
	SalamanderGeneral->SalPathAppend(uniqueFileName + strlen(fsName) + 1, file.Name, MAX_PATH);
	StringCchCopy(nameInCache, COUNTOF(nameInCache), file.Name);
	RightTrimFileName(nameInCache, -1);
	StringCchCopy(pluginPath, COUNTOF(pluginPath), m_szPath);
	SalamanderGeneral->SalPathAddBackslash(pluginPath, MAX_PATH);
	strcat_s(pluginPath, COUNTOF(pluginPath), file.Name);
	// jmena na disku jsou "case-insensitive", disk-cache je "case-sensitive", prevod
	// na mala pismena zpusobi, ze se disk-cache bude chovat take "case-insensitive"
	SalamanderGeneral->ToLowerCase(uniqueFileName);

	// ziskame jmeno kopie souboru v disk-cache
	BOOL fileExists;
	
	// some plugins use names with characters that are invalid for local filesystem
	MakeFileNameValid(nameInCache);
	
	const char *tmpFileName = salamander->AllocFileNameInCache(parent, uniqueFileName, nameInCache, NULL, fileExists);
	if (tmpFileName == NULL) return;  // fatal error

	// zjistime jestli je treba pripravit kopii souboru do disk-cache (download)
	BOOL newFileOK = FALSE;
	CQuadWord newFileSize(0, 0);
	if (!fileExists)
	{
		// download is needed

		const char *name = uniqueFileName + strlen(fsName) + 1;
		HRESULT hr;
		
		hr = SafeTcGetSingleFile(pluginPath, tmpFileName, FS_COPYFLAGS_OVERWRITE, file);
		
		if (hr == S_OK ||
			(hr == TC_E_READERROR && SalamanderGeneral->FileExists(tmpFileName)))
		{
			// download succeeded - at least partially

			newFileOK = TRUE;  // pokud nevyjde zjistovani velikosti souboru, zustane newFileSize nula (neni az tak dulezite)
			HANDLE file = HANDLES_Q(CreateFile(tmpFileName, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE,
				NULL, OPEN_EXISTING, 0, NULL));
			if (file != INVALID_HANDLE_VALUE)
			{
				// ignore the error
				// file size is not so important

				DWORD err;
				
				SalamanderGeneral->SalGetFileSize(file, newFileSize, err);  // chyby ignorujeme
				HANDLES(CloseHandle(file));
			}
		}
		else
		{
			// download error
		
			// do not display error message if the user cancelled
			// the download - user is aware that (s)he cannot
			// view the file
			if (hr != HRESULT_FROM_WIN32(ERROR_CANCELLED)) {
				TCHAR szFormat[64];
				TCHAR szCompactedFileName[64];
				TCHAR szMessage[512];

				PathCompactPathEx(szCompactedFileName, pluginPath,
					COUNTOF(szCompactedFileName), 0);
				LoadString(GetLangInstance(), IDS_DOWNLOADERR, szFormat,
					COUNTOF(szFormat));
				StringCchPrintf(szMessage, COUNTOF(szMessage), szFormat,
					szCompactedFileName);
				
				SalamanderGeneral->SalMessageBox(
					parent,
					szMessage,
					GetMsgBoxCaption(),
					MB_OK | MB_ICONERROR);
			}
		}
	}

	// open the viewer
	HANDLE fileLock;
	BOOL fileLockOwner;
	if (!fileExists && !newFileOK ||   // viewer otevreme jen pokud je kopie souboru v poradku
		!salamander->OpenViewer(parent, tmpFileName, &fileLock, &fileLockOwner))
	{   
		// pri chybe nulujeme "lock"
		fileLock = NULL;
		fileLockOwner = FALSE;
	}

	// jeste musime zavolat FreeFileNameInCache do paru k AllocFileNameInCache (propojime
	// viewer a disk-cache)
	salamander->FreeFileNameInCache(uniqueFileName, fileExists, newFileOK,
		newFileSize, fileLock, fileLockOwner, TRUE /* po zavreni vieweru se hned smazne */);
}


BOOL WINAPI
CPluginFSInterface::Delete(
	const char *fsName,
	int mode,
	HWND parent,
	int panel,
	int selectedFiles,
	int selectedDirs,
	BOOL &cancelOrError
)
{
	TCHAR szRootPathBuffer[MAX_PATH];
	TCHAR *pszRootPath;
	HRESULT hr = S_OK;
	
	CALL_STACK_MESSAGE1("CPluginFSInterface::Delete(, , , , , ,)");

#if 0
	if (selectedDirs > 0)
	{
		// recursive removing of directories not implemented yet
		TRACE_I("Recursive directory removal not yet implemented.");
		
		TCHAR szMessage[128];
		LoadString(GetLangInstance(), IDS_RMDIRNOTIMPL,
			szMessage, COUNTOF(szMessage));
		SalamanderGeneral->SalMessageBox(
			parent, szMessage, GetMsgBoxCaption(),
			MB_OK | MB_ICONWARNING);

		cancelOrError = TRUE;
		return FALSE;
	}
#endif

	if (mode == 1) {
		// display standard Salamander delete dialog
		cancelOrError = FALSE;
		return FALSE;
	}
	
	if (mode != 2) {
		TRACE_E("Unknown Delete() mode " << mode);
		cancelOrError = TRUE;
		return FALSE;
	}

	SalamanderGeneral->GetPanelPath(panel, szRootPathBuffer,
		COUNTOF(szRootPathBuffer), NULL, &pszRootPath, NULL);
	++pszRootPath; // points to ':', skip it

	CCopyMoveList fileList;
	hr = CreateOpList(panel, selectedFiles, selectedDirs, _T(""),
		OpListDelete, fileList);
	if (FAILED(hr))
	{
		if (IsDisplayableError(hr))
		{
			TCHAR szError[256];
			FormatErrorText(hr, szError, COUNTOF(szError));
			SalamanderGeneral->DialogError(parent, BUTTONS_OK, pszRootPath, szError, GetMsgBoxCaption());
		}
		cancelOrError = TRUE;
		return FALSE;
	}
	
	// reset the 'Cancelled' status
	g_oTcFsPlugin.WasOperationCancelled();

	UINT cTotal = (UINT)fileList.size();
	UINT cDeleted = 0;
	bool bSkipAll = false;

	bool bOldEnableProgress = g_oTcFsPlugin.EnableProgress(true);
	if (1 /*cTotal > 1 || selectedDirs > 0*/)
	{
		g_oTcFsPlugin.PopupProgress(cTotal);
	}
	g_oTcFsPlugin.StatusInfo(pszRootPath, FS_STATUS_START, FS_STATUS_OP_DELETE);

	// mode is 2 - actual delete operation
	POSITION pos = fileList.begin();
	while (pos != fileList.end())
	{
		const CCopyMoveItem &item = fileList.at(pos);

		g_oTcFsPlugin.AdvanceTotalProgress(cDeleted, item.GetRemoteFile(), NULL);

retry:
		if (item.GetAttributes() & FILE_ATTRIBUTE_DIRECTORY)
		{
			TRACE_I("RmDir: " << item.GetRemoteFile());
			hr = g_oTcFsPlugin.RemoveDirectory(item.GetRemoteFile());
		}
		else
		{
			TRACE_I("Del: " << item.GetRemoteFile());
			hr = g_oTcFsPlugin.DeleteFile(item.GetRemoteFile());
		}

		if (FAILED(hr))
		{
			// TODO: abort, retry, ignore
			TRACE_E("Fail: " << item.GetRemoteFile());
			
			if (!bSkipAll)
			{
				TCHAR szError[128];

				LoadString(GetLangInstance(),
					(item.GetAttributes() & FILE_ATTRIBUTE_DIRECTORY) ? 
					IDS_FAILRMDIR : IDS_FAILDELFILE,
					szError, COUNTOF(szError));
				
				int dlgres = SalamanderGeneral->DialogError(
					parent, BUTTONS_RETRYSKIPCANCEL,
					item.GetRemoteFile(), szError,
					GetMsgBoxCaption());

				switch (dlgres)
				{
					case DIALOG_RETRY:
						goto retry;

					case DIALOG_SKIP:
						break;

					case DIALOG_SKIPALL:
						bSkipAll = true;
						break;

					case DIALOG_CANCEL:
						goto cancelled;
					
					default:
						assert(0);
						goto cancelled;
				}
			}
		}
		
		if (g_oTcFsPlugin.WasOperationCancelled())
		{
			hr = HRESULT_FROM_WIN32(ERROR_CANCELLED);
			break;
		}

		++cDeleted;
		pos = fileList.next(pos);
	}

cancelled:
	g_oTcFsPlugin.StatusInfo(pszRootPath, FS_STATUS_END, FS_STATUS_OP_DELETE);
	g_oTcFsPlugin.EnableProgress(bOldEnableProgress);
	g_oTcFsPlugin.CloseProgress();

	SalamanderGeneral->PostRefreshPanelFS(this);
	
	cancelOrError = FAILED(hr);
	return SUCCEEDED(hr);
}


BOOL WINAPI
CPluginFSInterface::CopyOrMoveFromFS(
	BOOL copy,
	int mode,
	const char *fsName,
	HWND parent,
	int panel,
	int selectedFiles,
	int selectedDirs,
	char *targetPath,
	BOOL &operationMask,
	BOOL &cancelOrHandlePath,
	HWND dropTarget
)
{
	CALL_STACK_MESSAGE4("CPluginFSInterface::CopyOrMoveFromFS(%d, %d, , , , , , %s, , , )",
		copy, mode, targetPath);

	char pszPath[2 * MAX_PATH];
	char *pszOpMask = NULL;
	UINT uGetFileFlags = 0;
	operationMask = FALSE;
	cancelOrHandlePath = FALSE;
	HRESULT hr;
	
	if (!copy)
		uGetFileFlags |= FS_COPYFLAGS_MOVE;
	
	if (mode == 1) {
		// 1st CopyOrMoveFromFS() call

		m_bTraverseFailed = false;
		
#if 1
		if (targetPath[0] == TEXT('\0'))
		{
			int targetPanel;
			//targetPanel = (panel == PANEL_LEFT ? PANEL_RIGHT : PANEL_LEFT);
			targetPanel = PANEL_TARGET;
			int type;
			char *fs;
			if (SalamanderGeneral->GetPanelPath(targetPanel, pszPath, 2 * MAX_PATH, &type, &fs))
			{
				if (type == PATH_TYPE_FS &&
					(intptr_t)(fs - pszPath) == strlen(fsName) &&
					SalamanderGeneral->StrNICmp(pszPath, fsName, (int)(intptr_t)(fs - pszPath)) == 0)
					//SalamanderGeneral->GetPanelPluginFS(targetPanel) == this)
				{
					StringCchCopy(targetPath, 2*MAX_PATH, pszPath);
				}
			}
		}
#endif		
		
		if (targetPath[0] != TEXT('\0')) {
			SalamanderGeneral->SalPathAppend(targetPath, "*.*",
				2*MAX_PATH);
			// default akce = prace s cestou v cilovem panelu
			SalamanderGeneral->SetUserWorkedOnPanelPath(PANEL_TARGET);
		}
		
		// use standard Salamander dialog for target path
		cancelOrHandlePath = FALSE;
		return FALSE;
	}

	if (m_bTraverseFailed) {
		//cancelOrHandlePath = TRUE;
		return FALSE;
	}

	if (mode == 2) {		
		// target path exactly as entered by user
		// we can analyze it here
		// or let the Salamander do the work
		// we choose the second way here
		if (!PathIsDirectory(targetPath)) {
			cancelOrHandlePath = TRUE;
			return FALSE;
		}
	}

	if (mode == 4) {
		// Salamander failed to process target path
		// 'targetPath' obsahuje chybnou cestu, uzivatelovi byla chyba ohlasena, zbyva jen
		// ho nechat provest editaci cilove cesty
		return FALSE;   // zadost o standardni dialog
	}

	
	assert(mode == 2 || mode == 3 || mode == 5);
	if (mode != 2 && mode != 3 && mode != 5) {
		return FALSE;
	}

	// vyzvedneme hodnoty "Confirm on" z konfigurace
	BOOL bConfirmOnFileOverwrite;
	BOOL bConfirmOnDirOverwrite;
	BOOL bConfirmOnSystemHiddenFileOverwrite;
	BOOL bConfirmCreatePath;
	SalamanderGeneral->GetConfigParameter(SALCFG_CNFRMFILEOVER,
		&bConfirmOnFileOverwrite, sizeof(bConfirmOnFileOverwrite), NULL);
	SalamanderGeneral->GetConfigParameter(SALCFG_CNFRMDIROVER,
		&bConfirmOnDirOverwrite, sizeof(bConfirmOnDirOverwrite), NULL);
	SalamanderGeneral->GetConfigParameter(SALCFG_CNFRMSHFILEOVER,
		&bConfirmOnSystemHiddenFileOverwrite, sizeof(bConfirmOnSystemHiddenFileOverwrite), NULL);
	SalamanderGeneral->GetConfigParameter(SALCFG_CNFRMCREATEPATH,
		&bConfirmCreatePath, sizeof(bConfirmCreatePath), NULL);

	// najdeme si masku operace (cilova cesta je v 'targetPath')
	if (pszOpMask == NULL) {
		pszOpMask = targetPath;
		while (*pszOpMask != TEXT('\0'))
			pszOpMask++;
		pszOpMask++;
	}
	
	CCopyMoveList fileList;
	hr = CreateOpList(panel, selectedFiles, selectedDirs, targetPath,
		OpListCopyMove, fileList);

	if (FAILED(hr)) {
		//m_bTraverseFailed = true;
		//cancelOrHandlePath = TRUE;
		//return FALSE;
		return TRUE;
	}

	// TODO: Check free space
	// SalamanderGeneral->TestFreeSpace
	
	hr = SafeCopyFromFSByList(fileList, (copy != FALSE));

	// BUG 17: Panel is not refreshed when files/directories are moved
	//         away from it.
	// If moving files from the remote path, refresh the remote path
	// sice some files and/or directories may not be there.
	if (!copy)
	{
		SalamanderGeneral->PostRefreshPanelFS(this, FALSE);
	}

	if (hr == HRESULT_FROM_WIN32(ERROR_CANCELLED))
	{
		hr = S_OK;
	}

	return SUCCEEDED(hr);
}


BOOL WINAPI
CPluginFSInterface::CopyOrMoveFromDiskToFS(
	BOOL copy,
	int mode,
	const char *fsName,
	HWND parent,
	const char *sourcePath,
	SalEnumSelection2 next,
	void *nextParam,
	int sourceFiles,
	int sourceDirs,
	char *targetPath,
	BOOL *invalidPathOrCancel
)
{
	CALL_STACK_MESSAGE7("CPluginFSInterface::CopyOrMoveFromDiskToFS(%d, %d, , , %s, , , %d, %d, %s, )",
		copy, mode, sourcePath, sourceFiles, sourceDirs, targetPath);
	
	LPCTSTR pszSource;
	BOOL isDir;
	CQuadWord sourceSize;
	DWORD dwSourceAttr;
	FILETIME sourceLastWrite;
	BOOL errorOccured;
	HRESULT hr;

	if (invalidPathOrCancel)
		*invalidPathOrCancel = FALSE;
	
	if (mode == 1)
	{
		// request standard dialog
		SalamanderGeneral->SalPathAppend(targetPath, TEXT("*.*"), 2*MAX_PATH);
		return TRUE;
	}

	if (mode == 2 || mode == 3)
	{
		assert(next);
		
		CCopyMoveList fileList;
		TCHAR szRemote[MAX_PATH];
		TCHAR szLocal[MAX_PATH];

		while ((pszSource = next(parent, 1, NULL, &isDir, &sourceSize,
			&dwSourceAttr, &sourceLastWrite, nextParam, &errorOccured)) != NULL)
		{
			StringCchCopy(szLocal, COUNTOF(szLocal), sourcePath);
			SalamanderGeneral->SalPathAppend(szLocal, pszSource, COUNTOF(szLocal));

			StringCchCopy(szRemote, COUNTOF(szRemote), m_szPath);
			SalamanderGeneral->SalPathAddBackslash(szRemote, COUNTOF(szRemote));
			StringCchCat(szRemote, COUNTOF(szRemote), pszSource);
			
			CCopyMoveItem item(szRemote, szLocal, sourceSize,
				dwSourceAttr, sourceLastWrite);
			fileList.push_back(item);
		}

		hr = SafeCopyToFSByList(fileList, copy != FALSE);

		// Refreshnu panel vzdy, i kdyz upload selze, protoze alespon
		// cast se mohla uploadnout.
		SalamanderGeneral->PostRefreshPanelFS(this, TRUE);

		return TRUE;
	}
	
	return FALSE;  // neznamy 'mode'
}


BOOL WINAPI
CPluginFSInterface::ChangeAttributes(const char *fsName, HWND parent, int panel,
                                     int selectedFiles, int selectedDirs)
{
	return FALSE;
}


void WINAPI
CPluginFSInterface::ContextMenu(const char *fsName, HWND parent, int menuX, int menuY, int type,
                                int panel, int selectedFiles, int selectedDirs)
{
	if (type == fscmPathInPanel)
	{
		// Menu pro polozku filesystemu v change drive menu.

		enum MenuCommands
		{
			CMD_SHOWLOG = 128,
		};

		CGUIMenuPopupAbstract *popup = SalamanderGUI->CreateMenuPopup();
		assert(popup != NULL);
		MENU_ITEM_INFO mii = {0, };
		mii.Mask = MENU_MASK_TYPE | MENU_MASK_STRING | MENU_MASK_ID | MENU_MASK_STATE;
		mii.Type = MENU_TYPE_STRING;
		mii.String = SalamanderGeneral->LoadStr(GetLangInstance(), IDS_SHOWLOG);
		mii.ID = CMD_SHOWLOG;
		mii.State = m_oLogWindow.HasLog() ? 0 : MENU_STATE_GRAYED;
		popup->InsertItem(0, TRUE, &mii);
		DWORD cmd = popup->Track(MENU_TRACK_RETURNCMD, menuX, menuY, parent, NULL);
		switch (cmd)
		{
			case CMD_SHOWLOG:
				m_oLogWindow.Show(CLogWindow::ReasonUserRequest);
				break;
		}
		SalamanderGUI->DestroyMenuPopup(popup);
	}
}


void WINAPI
CPluginFSInterface::ShowProperties(const char *fsName, HWND parent, int panel,
                                   int selectedFiles, int selectedDirs)
{
	BOOL isDir;
	const CFileData *file;
	TCHAR szFullPath[MAX_PATH];

	file = SalamanderGeneral->GetPanelFocusedItem(panel, &isDir);
	if (file != NULL)
	{
		StringCchCopy(szFullPath, COUNTOF(szFullPath), m_szPath);
		SalamanderGeneral->SalPathAddBackslash(szFullPath, COUNTOF(szFullPath));
		StringCchCat(szFullPath, COUNTOF(szFullPath), file->Name);
		g_oTcFsPlugin.ExecuteFile(SalamanderGeneral->GetMainWindowHWND(), szFullPath, "properties");
	}
}


HRESULT CPluginFSInterface::SafeTcGetSingleFile(
	LPCTSTR pszRemoteName,
	LPCTSTR pszLocalName,
	UINT uFlags,
	const CFileData &file
)
{
	HRESULT hr;
	RemoteInfoStruct ri;

	ri.SizeLow = file.Size.LoDWord;
	ri.SizeHigh = file.Size.HiDWord;
	ri.Attr = file.Attr;
	ri.LastWriteTime = file.LastWrite;

	memset(&ri, 0, sizeof(RemoteInfoStruct));

	g_oTcFsPlugin.StatusInfo(pszRemoteName, FS_STATUS_START, FS_STATUS_OP_GET_SINGLE);
	hr = g_oTcFsPlugin.GetFile(pszRemoteName, pszLocalName, uFlags, &ri);
	g_oTcFsPlugin.StatusInfo(pszRemoteName, FS_STATUS_END, FS_STATUS_OP_GET_SINGLE);

	// close the progress window that the TC plugin may have opened
	g_oTcFsPlugin.CloseProgress();

	return hr;
}

 
HRESULT CPluginFSInterface::SafeTcGetSingleFileToCache(
	LPCTSTR pszRemoteName,
	LPTSTR pszLocalName,
	size_t cchLocalName,
	UINT uFlags,
	const CFileData &file
)
{
	HRESULT hr;
	BOOL alreadyExists;
	TCHAR szTempName[MAX_PATH];
	TCHAR szNameInCache[MAX_PATH];
	TCHAR szUniqueFileName[MAX_PATH];
	LPCTSTR pszCacheFile;
	
	if (cchLocalName < MAX_PATH)
		return HRESULT_FROM_WIN32(ERROR_INSUFFICIENT_BUFFER);

	pszLocalName[0] = TEXT('\0');

	StringCchCopy(szUniqueFileName, COUNTOF(szUniqueFileName), g_szAssignedFSName);
	StringCchCat(szUniqueFileName, COUNTOF(szUniqueFileName), ":");
	StringCchCat(szUniqueFileName, COUNTOF(szUniqueFileName), m_szPath);
	SalamanderGeneral->SalPathAppend(
		szUniqueFileName + g_cchAssignedFSName + 1,
		file.Name, COUNTOF(szUniqueFileName) - g_cchAssignedFSName - 1);
	SalamanderGeneral->ToLowerCase(szUniqueFileName);

	// look to the cache first if the file is not already downloaded
	if (SalamanderGeneral->GetFileFromCache(
		szUniqueFileName,
		pszCacheFile,
		g_hCacheLock))
	{
		StringCchCopy(pszLocalName, cchLocalName, pszCacheFile);
		return S_OK;
	}

	if (SalamanderGeneral->SalGetTempFileName(NULL, TEXT("tcfs"),
		szTempName, TRUE, NULL))
	{
		hr = SafeTcGetSingleFile(pszRemoteName, szTempName, uFlags, file);
		if (SUCCEEDED(hr)) {
			StringCchCopy(szNameInCache, COUNTOF(szNameInCache), file.Name);
			SalamanderGeneral->SalMakeValidFileNameComponent(szNameInCache);

			if (!SalamanderGeneral->MoveFileToCache(
				szUniqueFileName, szNameInCache,
				NULL, szTempName,
				file.Size, &alreadyExists))
			{
				hr = alreadyExists ?
					HRESULT_FROM_WIN32(ERROR_FILE_EXISTS) :
						E_FAIL;

				// to be able to delete files with
				// copied read-only attribute
				SetFileAttributes(pszLocalName,
					FILE_ATTRIBUTE_ARCHIVE);
				DeleteFile(pszLocalName);
			} else {
				if (!SalamanderGeneral->GetFileFromCache(
					szUniqueFileName,
					pszCacheFile,
					g_hCacheLock))
				{
					hr = E_FAIL;
				}

				StringCchCopy(pszLocalName, cchLocalName, pszCacheFile);
			}
		} else {
			assert(0);
		}
	} else {
		assert(0);
	}

	return hr;
}


HRESULT CPluginFSInterface::TraverseDirectories(
	LPCTSTR pszRemoteDir,
	LPCTSTR pszLocalDir,
	CCopyMoveList &list,
	bool bUsesWaitWindow,
	OpListMode mode
)
{
	ListT<CTraverseItem> traverse;
	HRESULT hr;
	HANDLE hFind;
	WIN32_FIND_DATA ffd;
	
	TCHAR szRemote[MAX_PATH], szLocal[MAX_PATH];
	StringCchCopy(szRemote, COUNTOF(szRemote), pszRemoteDir);
	SalamanderGeneral->SalPathRemoveBackslash(szRemote);
	StringCchCopy(szLocal, COUNTOF(szLocal), pszLocalDir);
	SalamanderGeneral->SalPathAddBackslash(szLocal, COUNTOF(szLocal));

	traverse.push_back(CTraverseItem(szRemote, szLocal,
		FILE_ATTRIBUTE_DIRECTORY));

	TRACE_I("CPluginFSInterface::TraverseDirectories");

	bool bOldEnableProgress = g_oTcFsPlugin.EnableProgress(false);
	
	while (!traverse.empty()) {
		const CTraverseItem thisTraverse = traverse.front();
		traverse.pop_front();

		g_oTcFsPlugin.StatusInfo(thisTraverse.GetRemoteDir(),
			FS_STATUS_START, FS_STATUS_OP_LIST);
		hr = g_oTcFsPlugin.FindFirst(
			&hFind,
			thisTraverse.GetRemoteDir(),
			&ffd);
		if (FAILED(hr)) {
			if (hr == HRESULT_FROM_WIN32(ERROR_NO_MORE_FILES)) {
				// empty directories should be also created
				
				StringCchCopy(szLocal, COUNTOF(szLocal), thisTraverse.GetLocalDir());
				SalamanderGeneral->SalPathRemoveBackslash(szLocal);
				
				assert(thisTraverse.GetAttributes() & FILE_ATTRIBUTE_DIRECTORY);
				 
				if (mode == OpListDelete)
				{
 					list.insert_sorted(CCopyMoveItem(
						thisTraverse.GetRemoteDir(),
						szLocal,
						CQuadWord(0, 0),
						thisTraverse.GetAttributes(),
						thisTraverse.GetLastWriteTime()),
						CCopyMoveItem::DeleteComparePredicate);

				}
				else
				{
					list.push_back(CCopyMoveItem(
						thisTraverse.GetRemoteDir(),
						szLocal,
						CQuadWord(0, 0),
						thisTraverse.GetAttributes(),
						thisTraverse.GetLastWriteTime(), 0));
				}
			}
			
			g_oTcFsPlugin.StatusInfo(thisTraverse.GetRemoteDir(),
				FS_STATUS_END, FS_STATUS_OP_LIST);
			continue;
		}

		do {
			if (bUsesWaitWindow) {
				if (SalamanderGeneral->GetSafeWaitWindowClosePressed()) {
					hr = HRESULT_FROM_WIN32(ERROR_CANCELLED);
					break;
				}
			}
			
			if (ffd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) {
				StringCchCopy(szRemote, COUNTOF(szRemote), thisTraverse.GetRemoteDir());
				SalamanderGeneral->SalPathAddBackslash(szRemote, COUNTOF(szRemote));
				StringCchCat(szRemote, COUNTOF(szRemote), ffd.cFileName);

				StringCchCopy(szLocal, COUNTOF(szLocal), thisTraverse.GetLocalDir());
				StringCchCat(szLocal, COUNTOF(szLocal), ffd.cFileName);
				SalamanderGeneral->SalPathAddBackslash(szLocal, COUNTOF(szLocal));
				
				traverse.push_back(CTraverseItem(
					szRemote, szLocal, ffd.dwFileAttributes, ffd.ftLastWriteTime));
			} else {
				StringCchCopy(szRemote, COUNTOF(szRemote), thisTraverse.GetRemoteDir());
				SalamanderGeneral->SalPathAddBackslash(szRemote, COUNTOF(szRemote));
				StringCchCat(szRemote, COUNTOF(szRemote), ffd.cFileName);

				StringCchCopy(szLocal, COUNTOF(szLocal), thisTraverse.GetLocalDir());
				StringCchCat(szLocal, COUNTOF(szLocal), ffd.cFileName);

				if (mode == OpListDelete)
				{
					list.insert_sorted(CCopyMoveItem(
						szRemote, szLocal,
						CQuadWord(ffd.nFileSizeLow, ffd.nFileSizeHigh),
						ffd.dwFileAttributes,
						ffd.ftLastWriteTime), CCopyMoveItem::DeleteComparePredicate);
				}
				else
				{
					list.push_back(CCopyMoveItem(
						szRemote, szLocal,
						CQuadWord(ffd.nFileSizeLow, ffd.nFileSizeHigh),
						ffd.dwFileAttributes,
						ffd.ftLastWriteTime, (int)_tcslen(ffd.cFileName)));
				}
			}

			hr = g_oTcFsPlugin.FindNext(hFind, &ffd);
		} while (SUCCEEDED(hr));

		g_oTcFsPlugin.FindClose(hFind);
		g_oTcFsPlugin.StatusInfo(thisTraverse.GetRemoteDir(),
			FS_STATUS_END, FS_STATUS_OP_LIST);

		if (mode == OpListDelete)
		{
			// directories must be included to remove them
			list.insert_sorted(CCopyMoveItem(
				thisTraverse.GetRemoteDir(), thisTraverse.GetLocalDir(),
				CQuadWord(0, 0),
				thisTraverse.GetAttributes(),
				thisTraverse.GetLastWriteTime()), CCopyMoveItem::DeleteComparePredicate);
		}
		
		if (FAILED(hr) && hr != HRESULT_FROM_WIN32(ERROR_NO_MORE_FILES))
			break;

		if (bUsesWaitWindow) {
			if (SalamanderGeneral->GetSafeWaitWindowClosePressed()) {
				hr = HRESULT_FROM_WIN32(ERROR_CANCELLED);
				break;
			}
		}
	}

	g_oTcFsPlugin.EnableProgress(bOldEnableProgress);

	if (hr == HRESULT_FROM_WIN32(ERROR_NO_MORE_FILES))
		hr = S_OK;	
	return hr;
}


HRESULT CPluginFSInterface::SafeCopyFromFSByList(
	CCopyMoveList &fileList,
	bool bCopy
)
{
	HRESULT hr = S_OK;
	RemoteInfoStruct ri;
	UINT iItem = 0;
	
	// reset the 'Cancelled' status
	g_oTcFsPlugin.WasOperationCancelled();
	
	if (fileList.empty())
		return S_OK;
	
	//TCHAR szOpPath[MAX_PATH];
	LPTSTR pszLastBackslash;
	TCHAR szLocalDir[MAX_PATH];
	DWORD dwAttr;
	OverwriteAction overwriteHiddenOrSystem = OverwriteAsk;
	OverwriteAction overwriteFile = OverwriteAsk;
	OverwriteAction rename = OverwriteAsk;
	int dlgres;

	/*StringCchCopy(szOpPath, COUNTOF(szOpPath), fileList.front().GetRemoteFile());
	pszLastBackslash = _tcsrchr(szOpPath, TEXT('\\'));
	if (pszLastBackslash)
		*pszLastBackslash = TEXT('\0');	*/

	g_oTcFsPlugin.PopupProgress((UINT)fileList.size());
	g_oTcFsPlugin.StatusInfo(TEXT("\\"), FS_STATUS_START, FS_STATUS_OP_GET_MULTI);
	
	while (!fileList.empty()) {
		const CCopyMoveItem &item = fileList.front();

		g_oTcFsPlugin.AdvanceTotalProgress(iItem, item.GetRemoteFile(), item.GetLocalFile());
		++iItem;

		StringCchCopy(szLocalDir, COUNTOF(szLocalDir), item.GetLocalFile());
		if (item.GetAttributes() & FILE_ATTRIBUTE_DIRECTORY) {
			SalamanderGeneral->SalPathRemoveBackslash(szLocalDir);
		} else {
			pszLastBackslash = _tcsrchr(szLocalDir, TEXT('\\'));
			if (pszLastBackslash)
				*pszLastBackslash = TEXT('\0');
		}
		
		// Workaround for NokiaFS that reports some directories ending
		// with dot (e.g. "Sporice displ."). More general solution would
		// be appropriate.
		size_t cchLocalDir = _tcslen(szLocalDir);
		if (cchLocalDir > 0 && szLocalDir[cchLocalDir - 1] == TEXT('.'))
		{
			szLocalDir[cchLocalDir - 1] = TEXT('\0');
		}

		if (!PathIsDirectory(szLocalDir)) {
			if (!SalamanderGeneral->CheckAndCreateDirectory(szLocalDir))
			{
				hr = HRESULT_FROM_WIN32(ERROR_ACCESS_DENIED);
				break;
			}
		}

		if (item.GetAttributes() & FILE_ATTRIBUTE_DIRECTORY) {
			// that was only directory - no need to download anything
			fileList.pop_front();
			continue;
		}

		// check for invalid characters in names
		TCHAR szLocalName[MAX_PATH];
		StringCchCopy(szLocalName, COUNTOF(szLocalName), item.GetLocalFile());
		int cchNamePart = item.GetFileNamePartLen();
		assert(cchNamePart > 0);
		PTSTR pszNamePart = NULL;
		if (cchNamePart >= 0)
		{
			pszNamePart = szLocalName + _tcslen(szLocalName) - cchNamePart;
			if (!SalamanderGeneral->SalIsValidFileNameComponent(pszNamePart))
			{
				bool bMakeValid = false;
				
				if (rename == OverwriteAsk)
				{
					TCHAR szRenameQuestion[256];
					LoadString(GetLangInstance(), IDS_MAKEVALID, szRenameQuestion, COUNTOF(szRenameQuestion));
					dlgres = SalamanderGeneral->DialogQuestion(
						SalamanderGeneral->GetMsgBoxParent(),
						BUTTONS_YESALLSKIPCANCEL, pszNamePart, szRenameQuestion, GetMsgBoxCaption());
					if (dlgres == DIALOG_YES) {
						// rename this file only
						bMakeValid = true;
					} else if (dlgres == DIALOG_ALL) {
						// rename this file and all others
						bMakeValid = true;
						rename = OverwriteAll;
					} else if (dlgres == DIALOG_SKIP) {
						// skip this file only
						fileList.pop_front();
						continue;
					} else if (dlgres == DIALOG_SKIPALL) {
						// skip file and all others
						rename = OverwriteSkip;
						fileList.pop_front();
						continue;
					} else if (dlgres == DIALOG_CANCEL) {
						// cancel the operation
						hr = HRESULT_FROM_WIN32(ERROR_CANCELLED);
						break;
					} else {
						assert(0);
					}
				}						   
				else if (rename == OverwriteAll)
				{
					// rename the file
					bMakeValid = true;
				}
				else if (rename == OverwriteSkip)
				{
					// skip this file
					fileList.pop_front();
					continue;	
				}
				else
				{
					assert(0);
				}

				if (bMakeValid)
				{
					SalamanderGeneral->SalMakeValidFileNameComponent(pszNamePart);
				}				
			}
		}

		TCHAR szLocalPath[MAX_PATH];
		StringCchCopy(szLocalPath, COUNTOF(szLocalPath), szLocalDir);
		SalamanderGeneral->SalPathAppend(szLocalPath, pszNamePart, COUNTOF(szLocalPath));
		
		dwAttr = GetFileAttributes(szLocalPath);
		if (dwAttr != INVALID_FILE_ATTRIBUTES) {
			if (dwAttr & (FILE_ATTRIBUTE_HIDDEN | FILE_ATTRIBUTE_SYSTEM)) {
				// confirm overwritting hidden or system file
			} else if (dwAttr & FILE_ATTRIBUTE_DIRECTORY) {
				// there already exists a directory with
				// the same name
			} else if (dwAttr & FILE_ATTRIBUTE_READONLY) {
				// confirm overwritting read only file
				// (if the user allows to overwrite the file,
				// temporary clear the r/o flag, since
				// the common OS routines usually used by the
				// TC plugins (e.g. CopyFile) fail on read
				// only files.

			} else {
				// confirm file overwrite
				if (overwriteFile == OverwriteAsk) {
					CFileData file = {0, };
					TCHAR info1[64], info2[64];
					UINT flags;
					TCHAR szFullRemoteName[MAX_PATH];

					StringCchPrintf(szFullRemoteName, COUNTOF(szFullRemoteName), TEXT("%s:%s"),
						g_szAssignedFSName, item.GetRemoteFile());

					info1[0] = TEXT('\0');
					if (SUCCEEDED(ReadFileData(NULL, szLocalPath, &file, &flags)))
					{
						FormatFileData(&file, info1, COUNTOF(info1), flags);	
					}

					info2[0] = TEXT('\0');
					if (SUCCEEDED(CopyItemToFileData(item, &file, &flags)))
					{
						FormatFileData(&file, info2, COUNTOF(info2), flags);
					}
					
					dlgres = SalamanderGeneral->DialogOverwrite(
						SalamanderGeneral->GetMsgBoxParent(),
						BUTTONS_YESALLSKIPCANCEL,
						szLocalPath,
						info1,
						szFullRemoteName,
						info2);
					if (dlgres == DIALOG_YES) {
						// overwrite this file only
					} else if (dlgres == DIALOG_ALL) {
						// overwrite this file and all others
						overwriteFile = OverwriteAll;
					} else if (dlgres == DIALOG_SKIP) {
						// skip this file only
						fileList.pop_front();
						continue;
					} else if (dlgres == DIALOG_SKIPALL) {
						// skip file and all others
						overwriteFile = OverwriteSkip;
						fileList.pop_front();
						continue;
					} else if (dlgres == DIALOG_CANCEL) {
						// cancel the operation
						hr = HRESULT_FROM_WIN32(ERROR_CANCELLED);
						break;
					} else {
						assert(0);
					}
				} else if (overwriteFile == OverwriteAll) {
					// go ahead and overwrite
				} else if (overwriteFile == OverwriteSkip) {
					// skip this file
					fileList.pop_front();
					continue;
				} else {
					assert(0);
				}
			}
		} else {
			// file doesn't exist - go ahead and download it
		}
		
		ri.SizeLow = item.GetSize().LoDWord;
		ri.SizeHigh = item.GetSize().HiDWord;
		ri.Attr = item.GetAttributes();
		ri.LastWriteTime = item.GetLastWriteTime();
				
		hr = g_oTcFsPlugin.GetFile(
			item.GetRemoteFile(),
			szLocalPath,
			FS_COPYFLAGS_OVERWRITE | (bCopy ? 0 : FS_COPYFLAGS_MOVE),
			&ri);

		if (FAILED(hr))
		{
			// TODO: Abort, retry, ignore?
			//SalamanderGeneral->DialogError();
			hr = S_OK;
			//break;
		}
		
		//TRACE_I(item.GetLocalFile());
		//TRACE_I(item.GetRemoteFile());
		
		fileList.pop_front();

		if (g_oTcFsPlugin.WasOperationCancelled()) {
			hr = HRESULT_FROM_WIN32(ERROR_CANCELLED);
			break;
		}

		g_oTcFsPlugin.AdvanceTotalProgress(iItem, NULL, NULL);
	}

	g_oTcFsPlugin.StatusInfo(TEXT("\\"), FS_STATUS_END, FS_STATUS_OP_GET_MULTI);
	g_oTcFsPlugin.CloseProgress();

	return hr;
}


HRESULT CPluginFSInterface::SafeCopyToFSByList(
	CCopyMoveList &fileList, 
	bool bCopy
)
{
	HRESULT hr = S_OK;
	CDirectoryCache dirCache;
	TCHAR szRemotePath[MAX_PATH];
	HRESULT hr2;
	OverwriteAction overwriteFile = OverwriteAsk;
	int dlgres;
	UINT iItem = 0;
	
	if (fileList.empty())
		return S_OK;

	hr = dirCache.PreCache(fileList);
#ifdef _DEBUG
	dirCache.Dump();
#endif

	// reset the 'Cancelled' status
	g_oTcFsPlugin.WasOperationCancelled();

	// Dircache precaching might already made progress pop up during dir listing,
	// reset progress total item count with the "force" flag.
	UINT cTotalItems = (UINT)fileList.size();
	g_oTcFsPlugin.PopupProgress(cTotalItems, true);
	g_oTcFsPlugin.StatusInfo(TEXT("\\"), FS_STATUS_START, FS_STATUS_OP_PUT_MULTI);
	
	while (!fileList.empty())
	{
		const CCopyMoveItem &item = fileList.front();

		g_oTcFsPlugin.AdvanceTotalProgress(iItem, item.GetRemoteFile(), item.GetLocalFile());
		++iItem;

		StringCchCopy(szRemotePath, COUNTOF(szRemotePath),
			item.GetRemoteFile());
		hr2 = dirCache.DirectoryExistsModifyInPlace(szRemotePath,
			item.GetAttributes());
		if (hr2 != S_OK) // may be S_FALSE if the directory is known to not exist or AS_E_UNCACHED if the precaching is disabled
		{
			// directory does not exist
			hr2 = CreateRemoteDirectoryStructure(dirCache, szRemotePath);
		}

		if ((item.GetAttributes() & FILE_ATTRIBUTE_DIRECTORY) == 0)
		{
			hr = g_oTcFsPlugin.PutFile(
				item.GetLocalFile(),
				item.GetRemoteFile(),
				bCopy ? 0 : FS_COPYFLAGS_MOVE);

			if (hr == HRESULT_FROM_WIN32(ERROR_FILE_EXISTS) ||
				hr == TC_E_RESUMEALLOWED)
			{
				// file already exists, check if we
				// can overwrite it
				// confirm file overwrite
				if (overwriteFile == OverwriteAsk) {
					CFileData file = {0, };
					TCHAR info1[64], info2[64];
					UINT flags;
					TCHAR szFullRemoteName[MAX_PATH];

					StringCchPrintf(szFullRemoteName, COUNTOF(szFullRemoteName), TEXT("%s:%s"),
						g_szAssignedFSName, item.GetRemoteFile());

					info1[0] = TEXT('\0');
#if 0
					// copy item contains info about *local* file
					if (SUCCEEDED(CopyItemToFileData(item, &file, &flags)))
					{
						FormatFileData(&file, info1, COUNTOF(info1), flags);
					}
#endif
					
					info2[0] = TEXT('\0');
					if (SUCCEEDED(ReadFileData(NULL, item.GetLocalFile(), &file, &flags)))
					{
						FormatFileData(&file, info2, COUNTOF(info2), flags);	
					}
					
					dlgres = SalamanderGeneral->DialogOverwrite(
						SalamanderGeneral->GetMsgBoxParent(),
						BUTTONS_YESALLSKIPCANCEL,
						szFullRemoteName,
						info1,
						item.GetLocalFile(),
						info2);
					if (dlgres == DIALOG_YES) {
						// overwrite this file only
					} else if (dlgres == DIALOG_ALL) {
						// overwrite this file and all others
						overwriteFile = OverwriteAll;
					} else if (dlgres == DIALOG_SKIP) {
						// skip this file only
						fileList.pop_front();
						continue;
					} else if (dlgres == DIALOG_SKIPALL) {
						// skip file and all others
						overwriteFile = OverwriteSkip;
						fileList.pop_front();
						continue;
					} else if (dlgres == DIALOG_CANCEL) {
						// cancel the operation
						hr = HRESULT_FROM_WIN32(ERROR_CANCELLED);
						break;
					} else {
						assert(0);
					}
				} else if (overwriteFile == OverwriteAll) {
					// go ahead and overwrite
				} else if (overwriteFile == OverwriteSkip) {
					// skip this file
					fileList.pop_front();
					continue;
				} else {
					assert(0);
				}

				// try once more and overwrite
				hr = g_oTcFsPlugin.PutFile(
					item.GetLocalFile(),
					item.GetRemoteFile(),
					FS_COPYFLAGS_OVERWRITE |
						(bCopy ? 0 : FS_COPYFLAGS_MOVE));
			}

			if (FAILED(hr))
			{
				// TODO: Abort, retry, ignore?
				MessageBeep(MB_ICONERROR);
				break;
			}

			g_oTcFsPlugin.AdvanceTotalProgress(iItem, NULL, NULL);
		}
		
		fileList.pop_front();
		
		if (g_oTcFsPlugin.WasOperationCancelled()) {
			hr = HRESULT_FROM_WIN32(ERROR_CANCELLED);
			break;
		}	
	}

	g_oTcFsPlugin.StatusInfo(TEXT("\\"), FS_STATUS_END, FS_STATUS_OP_PUT_MULTI);
	g_oTcFsPlugin.CloseProgress();

	return hr;
}


HRESULT CPluginFSInterface::CreateRemoteDirectoryStructure(
	CDirectoryCache &cache,
	LPCTSTR pszDirectory
)
{
	TCHAR szRemotePath[MAX_PATH];
	HRESULT hr;
	int cLevels;
	HANDLE hDir;
	LPCTSTR pszPathToCreate;
	bool bNokiaFs = g_oShimMgr.IsShimActive("nokiafs");

	for (;;)
	{
		// find the lowest level directory that does not exists yet
		hDir = cache.FirstNonExistentDirectory(pszDirectory,
			&cLevels, &hr);
		if (hDir == NULL)
		{
			// directory exists or error
			break;
		}
		
		// get the path from handle
		pszPathToCreate = cache.GetDirectoryPath(hDir, szRemotePath,
			COUNTOF(szRemotePath));

		if (!bNokiaFs || (bNokiaFs && FsPathDepth(pszPathToCreate) >= 2)) // see NokiaFS shim
		{		
			// actually create the dir
			TRACE_I(pszPathToCreate);
			hr = g_oTcFsPlugin.MkDir(pszPathToCreate);
			
			if (hr == TC_E_MKDIRFAIL)
			{
				// Ignore if the TC plugin MkDir function
				// returns false, some plugins (NokiaFS)
				// returns false if the directory already
				// exists.			 
				hr = S_OK;
			}

			if (FAILED(hr))
			{
				break;
			}
		}
		
		// directory successfuly created - update its cache status
		cache.UpdateDirectoryStatus(hDir, S_OK, false);
	}

	return hr;
}


bool CPluginFSInterface::IsValidFileNameChar(__in TCHAR ch)
{
	switch (ch)
	{
		case TEXT('<'):
		case TEXT('>'):
		case TEXT(':'):
		case TEXT('"'):
		case TEXT('/'):
		case TEXT('\\'):
		case TEXT('|'):
		case TEXT('*'):
		case TEXT('?'):
			return false;
	}
	
	return true;	
}


void CPluginFSInterface::MakeFileNameValid(__inout_z LPTSTR pszFileName)
{
#if 0
	while (*pszFileName)
	{
		if (!IsValidFileNameChar(*pszFileName))
		{
			*pszFileName = TEXT('_');
		}
		
		++pszFileName;
	}
#else
	SalamanderGeneral->SalMakeValidFileNameComponent(pszFileName);
#endif
}


HRESULT CPluginFSInterface::CreateOpList(
	int panel,
	int selectedFiles,
	int selectedDirs,
	PCTSTR targetPath,
	OpListMode mode,
	CCopyMoveList &fileList
)
{
	HRESULT hr;
	TCHAR szTraversingFmt[64];
	TCHAR szName[64];
	TCHAR szTraversing[128];
	LoadString(GetLangInstance(), IDS_TRAVERSING, szTraversingFmt, COUNTOF(szTraversingFmt));
	g_oTcFsPlugin.GetRootName(szName, COUNTOF(szName));
	StringCchPrintf(szTraversing, COUNTOF(szTraversing), szTraversingFmt, szName);
	SalamanderGeneral->CreateSafeWaitWindow(
		szTraversing,
		NULL,	// caption
		500,	// delay
		TRUE,	// close button
		SalamanderGeneral->GetMainWindowHWND());
	
	const CFileData *file = NULL; // ukazatel na soubor/adresar v panelu, ktery se ma zpracovat
	BOOL isDir = FALSE;  // TRUE pokud 'f' je adresar
	BOOL focused = (selectedFiles == 0 && selectedDirs == 0);
	int index = 0;
	bool bOldProgressEnable = g_oTcFsPlugin.EnableProgress(false);
	TCHAR szRemote[MAX_PATH]; 
	TCHAR szLocal[MAX_PATH];

	for (;;) {
		// vyzvedneme data o zpracovavanem souboru
		if (focused) {
			file = SalamanderGeneral->GetPanelFocusedItem(panel, &isDir);
		} else {
			file = SalamanderGeneral->GetPanelSelectedItem(panel, &index, &isDir);
		}
		
		if (file) {
			StringCchCopy(szRemote, COUNTOF(szRemote), m_szPath);
			SalamanderGeneral->SalPathAddBackslash(szRemote, COUNTOF(szRemote));
			StringCchCat(szRemote, COUNTOF(szRemote), file->Name);
			
			StringCchCopy(szLocal, COUNTOF(szLocal), targetPath);
			SalamanderGeneral->SalPathAddBackslash(szLocal, COUNTOF(szLocal));
			StringCchCat(szLocal, COUNTOF(szLocal), file->Name);

			if (isDir) {
				hr = TraverseDirectories(szRemote, szLocal, fileList, true, mode);
			} else {
				fileList.push_back(CCopyMoveItem(
					szRemote, szLocal, file->Size,
					file->Attr, file->LastWrite,
					(int)_tcslen(file->Name)));
				hr = S_OK;
			}
		} else {
			// no more selected files
			break;
		}

		if (FAILED(hr) || focused || file == NULL)
			break;

		if (SalamanderGeneral->GetSafeWaitWindowClosePressed()) {
			hr = HRESULT_FROM_WIN32(ERROR_CANCELLED);
			break;
		}
	}

	g_oTcFsPlugin.EnableProgress(bOldProgressEnable);
	SalamanderGeneral->DestroySafeWaitWindow();

	return hr;
}


/*static*/ HRESULT CPluginFSInterface::CopyItemToFileData(
	const CCopyMoveItem &item,
	__out CFileData *pFile,
	__out_opt UINT *puValidMask
)
{
	pFile->Size = item.GetSize();
	pFile->SizeValid = TRUE;

	pFile->LastWrite = item.GetLastWriteTime();
	
	if (puValidMask)
	{
		*puValidMask = VALID_DATA_SIZE;
		if (IsValidFiletime(&pFile->LastWrite))
		{
			*puValidMask |= VALID_DATA_TIME;
		}
	}

	return S_OK;
}


void CPluginFSInterface::OnTcFsConnect(LPCTSTR pszPath)
{
}

void CPluginFSInterface::OnTcFsDisconnect()
{
}

void CPluginFSInterface::OnTcFsDetails(LPCTSTR pszDetails)
{
}

void CPluginFSInterface::OnTcFsTransferComplete(LPCTSTR pszSource, LPCTSTR pszDestination)
{
}

void CPluginFSInterface::OnTcFsConnectComplete()
{
}

void CPluginFSInterface::OnTcFsError(LPCTSTR pszError)
{
}

void CPluginFSInterface::OnTcFsOperationComplete(LPCTSTR pszDetails)
{
}

void CPluginFSInterface::OnTcFsLog(UINT uMsgType, LPCTSTR pszMessage)
{
	if (uMsgType == MSGTYPE_CONNECT && m_oLogWindow.DoesConnectClearLog())
	{
		m_oLogWindow.Clear();
	}
	
	m_oLogWindow.LogMessage(pszMessage);
	
	CLogWindow::ShowReason reason = CLogWindow::ReasonMessage;
	if (uMsgType == MSGTYPE_IMPORTANTERROR)
	{
		reason = CLogWindow::ReasonError;
	}
	else if (uMsgType == MSGTYPE_CONNECT)
	{
		reason = CLogWindow::ReasonConnect;
	}

	m_oLogWindow.Show(reason);
}
