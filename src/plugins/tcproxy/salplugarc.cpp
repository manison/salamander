#include "precomp.h"
#include "resource.h"
#include "salplug.h"
#include "tcpack.h"
#include "globals.h"
#include "utils.h"
#include "lang\lang.rh"
#include "requestdlg.h"
#include "dynlist.h"
#include "tcplug.h"
#include "newarcdlg.h"
#include "fence.h"
#include "thunk.h"


CPluginInterfaceForArchiver::Operation CPluginInterfaceForArchiver::m_currentOperation;
CSalamanderForOperationsAbstract *CPluginInterfaceForArchiver::m_pOperations;
CQuadWord CPluginInterfaceForArchiver::m_total1;
CQuadWord CPluginInterfaceForArchiver::m_total2;
CQuadWord CPluginInterfaceForArchiver::m_size1;
CQuadWord CPluginInterfaceForArchiver::m_size2;
TCHAR CPluginInterfaceForArchiver::m_szLine[1024];
bool CPluginInterfaceForArchiver::m_bCancelled;


CArchiveHandle::CArchiveHandle(CPluginInterfaceForArchiver *pChief, HANDLE hArc)
	: m_chief(*pChief), m_tcPacker(g_oTcPackPlugin), m_hArc(hArc)
{
	HRESULT hr;

	m_pProcessDataProcThunk = NULL;
	m_pChangeVolProcThunk = NULL;

	if (m_tcPacker.NeedsProcessDataProc())
	{
		PFN_ProcessDataProcThunkTarget pfnProcessData = &CArchiveHandle::ProcessDataProcThunkTarget;
		m_pProcessDataProcThunk = new ThisCallThunk();
		void *pfnProcessDataThunk = m_pProcessDataProcThunk->Init((UINT_PTR)(void *&)(pfnProcessData), 2, this);
		hr = m_tcPacker.SetProcessDataProc(m_hArc, (tProcessDataProc)pfnProcessDataThunk);
		assert(SUCCEEDED(hr));
	}

	if (m_tcPacker.NeedsChangeVolProc())
	{
		PFN_ChangeVolProcThunkTarget pfnChangeVol = &CArchiveHandle::ChangeVolProcThunkTarget;
		m_pChangeVolProcThunk = new ThisCallThunk();
		void *pfnChangeVolThunk = m_pChangeVolProcThunk->Init((UINT_PTR)(void *&)(pfnChangeVol), 2, this);
		hr = m_tcPacker.SetChangeVolProc(m_hArc, (tChangeVolProc)pfnChangeVolThunk);
		assert(SUCCEEDED(hr));
	}
}


CArchiveHandle::~CArchiveHandle()
{
	HRESULT hr = m_tcPacker.CloseArchive(m_hArc);
	assert(SUCCEEDED(hr));
	m_hArc = INVALID_HANDLE_VALUE;

	delete m_pProcessDataProcThunk;
	delete m_pChangeVolProcThunk;
}


int CArchiveHandle::ChangeVolProcThunkTarget(char *ArcName, int Mode)
{
	// For now just forward.
	return m_chief.ChangeVolProc(ArcName, Mode);
}


int CArchiveHandle::ProcessDataProcThunkTarget(char *FileName, int Size)
{
	// For now just forward.
	return m_chief.ProcessDataProc(FileName, Size);
}


////////////////////////////////////////////////////////////////////////////////


CPluginInterfaceForArchiver::CPluginInterfaceForArchiver()
{
	m_pOperations = NULL;
	m_currentOperation = OperationNone;
}


CPluginInterfaceForArchiver::~CPluginInterfaceForArchiver()
{
}


BOOL WINAPI CPluginInterfaceForArchiver::ListArchive(
	CSalamanderForOperationsAbstract *salamander,
	const char *fileName,
	CSalamanderDirectoryAbstract *dir,
	CPluginDataInterfaceAbstract *&pluginData
)
{
	HRESULT hr;
	CArchiveHandle *pArchiveHandle;
	tHeaderDataEx sHeaderData = {0, };
	CFileData file;
	TCHAR szPath[MAX_PATH];

	hr = OpenArchive(fileName, PK_OM_LIST, pArchiveHandle);
	if (SUCCEEDED(hr))
	{
		while ((hr = g_oTcPackPlugin.ReadHeader(pArchiveHandle->GetArchiveHandle(), &sHeaderData)) == S_OK)
		{
			if (SUCCEEDED(HeaderDataToSalFileData(file, szPath, COUNTOF(szPath), sHeaderData)))
			{
				if (file.Attr & FILE_ATTRIBUTE_DIRECTORY)
					dir->AddDir(szPath, file, NULL);
				else
					dir->AddFile(szPath, file, NULL);
			}
			
			hr = g_oTcPackPlugin.ProcessFile(pArchiveHandle->GetArchiveHandle(), PK_SKIP, NULL, NULL);
			if (FAILED(hr))
			{
				break;
			}

			memset(&sHeaderData, 0, sizeof(sHeaderData));
		}
		CloseArchive(pArchiveHandle);

		// If OpenArchive succeeds, then succeed the whole operation,
		// TC behaves this way even if ReadHeader returns error.
		// (ICLRead returns E_BAD_ARCHIVE)
		assert(hr == TC_E_END_ARCHIVE);
		hr = TC_E_END_ARCHIVE;
	}

	if (hr == TC_E_END_ARCHIVE)
	{
		hr = S_OK;
	}
	
	return SUCCEEDED(hr);
}


BOOL WINAPI CPluginInterfaceForArchiver::UnpackArchive(
	CSalamanderForOperationsAbstract *salamander,
	const char *fileName,
	CPluginDataInterfaceAbstract *pluginData,
	const char *targetDir,
	const char *archiveRoot,
	SalEnumSelection next,
	void *nextParam
)
{
	HRESULT hr;
	CCopyMoveList fileList;
 	TCHAR szDstPath[MAX_PATH];
	TCHAR szSrcPath[MAX_PATH];
	const char *pszName;
	BOOL bIsDir;
	CQuadWord size;
	const CFileData *fileData;
	HWND hwndParent;
	int error = SALENUM_SUCCESS;

	LoadString(GetLangInstance(), IDS_UNPACK, szSrcPath, COUNTOF(szSrcPath));
	salamander->OpenProgressDialog(szSrcPath, FALSE, NULL, FALSE);
	LoadString(GetLangInstance(), IDS_PREPARING, szSrcPath, COUNTOF(szSrcPath));
	salamander->ProgressDialogAddText(szSrcPath, FALSE);
	hwndParent = salamander->ProgressGetHWND();

	while ((pszName = next(hwndParent, 1, &bIsDir, &size, &fileData, nextParam, &error)) != NULL)
	{
		StringCchCopy(szDstPath, COUNTOF(szDstPath), targetDir);
		SalamanderGeneral->SalPathAppend(szDstPath, pszName, COUNTOF(szDstPath));
		StringCchCopy(szSrcPath, COUNTOF(szSrcPath), archiveRoot);
		SalamanderGeneral->SalPathAppend(szSrcPath, pszName, COUNTOF(szSrcPath));
		CCopyMoveItem item(szSrcPath, szDstPath, size, fileData->Attr, fileData->LastWrite);
		fileList.push_back(item);
	}

	if (error == SALENUM_CANCEL)
	{
		return FALSE;
	}

	m_currentOperation = OperationUnpackPanel;
	m_pOperations = salamander;
	
	hr = UnpackArchiveWorker(salamander, fileName, targetDir, &fileList, NULL);
	
	m_pOperations = NULL;
	m_currentOperation = OperationNone;

	if (FAILED(hr))
	{
		DisplayPackError(hr);
	}
	
	return SUCCEEDED(hr);
}


BOOL WINAPI CPluginInterfaceForArchiver::UnpackOneFile(
	CSalamanderForOperationsAbstract *salamander,
	const char *fileName,
	CPluginDataInterfaceAbstract *pluginData,
	const char *nameInArchive,
	const CFileData *fileData,
	const char *targetDir,
	const char *newFileName,
	BOOL *renamingNotSupported
)
{
	HRESULT hr;
	CArchiveHandle *pArchiveHandle;
	tHeaderDataEx sHeaderData = {0, };
	int nOp;
	TCHAR szDstPath[MAX_PATH];

	hr = OpenArchive(fileName, PK_OM_EXTRACT, pArchiveHandle);
	if (SUCCEEDED(hr))
	{
		while ((hr = g_oTcPackPlugin.ReadHeader(pArchiveHandle->GetArchiveHandle(), &sHeaderData)) == S_OK)
		{
			if (strcmp(sHeaderData.FileName, nameInArchive) == 0)
			{
				nOp = PK_EXTRACT;
			}
			else
			{
				nOp = PK_SKIP;
			}

			StringCchCopy(szDstPath, COUNTOF(szDstPath), targetDir);
			PathAppend(szDstPath, newFileName ? newFileName : fileData->Name);
			hr = g_oTcPackPlugin.ProcessFile(pArchiveHandle->GetArchiveHandle(), nOp, NULL, szDstPath);
			if (FAILED(hr))
			{
				break;
			}

			if (nOp == PK_EXTRACT)
			{
				// Exit the loop, since we extracted the file
				// (or at least tried to).
				break;
			}
			
			memset(&sHeaderData, 0, sizeof(sHeaderData));
		}
		CloseArchive(pArchiveHandle);
	}

	if (hr == TC_E_END_ARCHIVE)
	{
		hr = S_OK;
	}
	
	return SUCCEEDED(hr);
}


BOOL WINAPI CPluginInterfaceForArchiver::PackToArchive(
	CSalamanderForOperationsAbstract *salamander,
	const char *fileName,
	const char *archiveRoot,
	BOOL move,
	const char *sourcePath,
	SalEnumSelection2 next,
	void *nextParam
)
{
	HRESULT hr = S_OK;
	int nFlags;
	CDynamicStringList list;
	UINT nMaxFiles = (g_oTcPackPlugin.GetPackerCaps() & PK_CAPS_MULTIPLE) ? UINT_MAX : 1;
	PCTSTR pszItem;
	HWND hwndParent = GetMsgBoxParentHWND();
	BOOL bIsDir;
	BOOL bErrorOccured;
	UINT uOperation;
	UINT cItems = 0;
	int nEnumMode;
	TCHAR szLine[MAX_PATH];
	CQuadWord itemSize;	

	CNewArcDlg dlg(fileName, &g_oTcPackPlugin);
	if (dlg.DoModal(hwndParent) != IDOK)
	{
		return FALSE;
	}

	nFlags = dlg.GetPackFlags();

	if (PathFileExists(fileName))
	{
		uOperation = PK_CAPS_MODIFY;
	}
	else
	{
		uOperation = PK_CAPS_NEW;
	}

	if ((g_oTcPackPlugin.GetPackerCaps() & uOperation) == 0)
	{
		DisplayPackError(TC_E_NOT_SUPPORTED);
		return FALSE;
	}

	if (move)
	{
		nFlags |= PK_PACK_MOVE_FILES;
	}

	
	LoadString(GetLangInstance(), IDS_PACK, szLine, COUNTOF(szLine));
	salamander->OpenProgressDialog(szLine, TRUE, NULL, FALSE);
	LoadString(GetLangInstance(), IDS_PREPARING, szLine, COUNTOF(szLine));
	salamander->ProgressDialogAddText(szLine, FALSE);
	m_total1.Set(0, 0);
	m_total2.Set(0, 0);
	m_size1.Set(0, 0);
	m_size2.Set(0, 0);
	m_szLine[0] = TEXT('\0');
	m_bCancelled = false;

	nEnumMode = dlg.RecurseDirs() ? 1 : 0;
	while ((pszItem = (*next)(hwndParent, nEnumMode, NULL, &bIsDir, &itemSize, NULL, NULL, nextParam, &bErrorOccured)) != NULL)
	{
		if (bIsDir)
		{
			TCHAR szDirItem[1024];
			StringCchCopy(szDirItem, COUNTOF(szDirItem), pszItem);
			StringCchCat(szDirItem, COUNTOF(szDirItem), TEXT("\\"));
			if (!list.Append(pszItem))
			{
				hr = E_OUTOFMEMORY;
				break;
			}
		}
		else
		{
			if (!list.Append(pszItem))
			{
				hr = E_OUTOFMEMORY;
				break;
			}
		}

		if (!salamander->ProgressAddSize(0, TRUE))
		{
			hr = HRESULT_FROM_WIN32(ERROR_CANCELLED);
			break;
		}

		++cItems;
		m_total1 += itemSize;
	}

	if (bErrorOccured)
	{
		salamander->CloseProgressDialog();
		return FALSE;
	}

	salamander->ProgressSetTotalSize(CQuadWord(-1, -1), m_total1);

	if (SUCCEEDED(hr))
	{
		if (archiveRoot && *archiveRoot == TEXT('\0'))
		{
			archiveRoot = NULL;
		}

		// the source path must end with backslash, otherwise some
		// TC plugins may fail
		TCHAR szSrcPath[1024];
		StringCchCopy(szSrcPath, COUNTOF(szSrcPath), sourcePath);
		SalamanderGeneral->SalPathAddBackslash(szSrcPath, COUNTOF(szSrcPath));
		
		m_currentOperation = OperationPack;
		m_pOperations = salamander;
		
		hr = g_oTcPackPlugin.PackFiles(fileName, archiveRoot, szSrcPath, list.GetList(), nFlags);

		m_pOperations = NULL;
		m_currentOperation = OperationNone;
	}

	salamander->CloseProgressDialog();

	if (FAILED(hr))
	{
		DisplayPackError(hr);
	}

	return SUCCEEDED(hr);
}


BOOL WINAPI CPluginInterfaceForArchiver::DeleteFromArchive(
	CSalamanderForOperationsAbstract *salamander,
	const char *fileName,
	CPluginDataInterfaceAbstract *pluginData,
	const char *archiveRoot,
	SalEnumSelection next,
	void *nextParam
)
{
	HRESULT hr = S_OK;
	CDynamicStringList list;
	PCTSTR pszItem;
	BOOL bIsDir;
	TCHAR szFullName[1024];
	DWORD cItems = 0;
	HWND hwndParent;
	int error = SALENUM_SUCCESS;
	
	if ((g_oTcPackPlugin.GetPackerCaps() & PK_CAPS_DELETE) == 0)
	{
		DisplayPackError(TC_E_NOT_SUPPORTED);
		return FALSE;
	}

	LoadString(GetLangInstance(), IDS_DELETE, szFullName, COUNTOF(szFullName));
	salamander->OpenProgressDialog(szFullName, FALSE, NULL, FALSE);
	LoadString(GetLangInstance(), IDS_PREPARING, szFullName, COUNTOF(szFullName));
	salamander->ProgressDialogAddText(szFullName, FALSE);
	hwndParent = salamander->ProgressGetHWND();

	while ((pszItem = (*next)(hwndParent, 1, &bIsDir, NULL, NULL, nextParam, &error)) != NULL)
	{
		StringCchCopy(szFullName, COUNTOF(szFullName), archiveRoot);
		SalamanderGeneral->SalPathAppend(szFullName, pszItem, COUNTOF(szFullName));
		
		if (bIsDir)
		{
			StringCchCat(szFullName, COUNTOF(szFullName), TEXT("\\"));
		}
		
		if (!list.Append(szFullName))
		{
			hr = E_OUTOFMEMORY;
			break;
		}

		++cItems;
	}

	if (error == SALENUM_CANCEL)
	{
		return FALSE;
	}

	if (SUCCEEDED(hr))
	{
		m_total1.Set(cItems, 0);
		salamander->ProgressSetTotalSize(m_total1, CQuadWord(-1, -1));
		m_szLine[0] = TEXT('\0');
		
		m_currentOperation = OperationDelete;
		m_pOperations = salamander;
		m_bCancelled = false;

		hr = g_oTcPackPlugin.DeleteFiles(fileName, list.GetList());

		m_pOperations = NULL;
		m_currentOperation = OperationNone;		
	}

	salamander->CloseProgressDialog();

	if (FAILED(hr))
	{
		DisplayPackError(hr);
	}
	
	return SUCCEEDED(hr);
}


BOOL WINAPI CPluginInterfaceForArchiver::UnpackWholeArchive(
	CSalamanderForOperationsAbstract *salamander,
	const char *fileName,
	const char *mask,
	const char *targetDir,
	BOOL delArchiveWhenDone,
	CDynamicString *archiveVolumes
)
{
	HRESULT hr;
	CSalamanderMaskGroup *pMask;
	int iMaskErrorPos;
	TCHAR szTitle[128];

	pMask = SalamanderGeneral->AllocSalamanderMaskGroup();
	assert(pMask != NULL);
	pMask->SetMasksString(mask, FALSE);
	if (!pMask->PrepareMasks(iMaskErrorPos))
	{
		SHCreateDirectoryEx(NULL, targetDir, NULL);
		return FALSE;
	}

	LoadString(GetLangInstance(), IDS_UNPACK, szTitle, COUNTOF(szTitle));
	salamander->OpenProgressDialog(szTitle, FALSE, NULL, FALSE);	
	
	m_currentOperation = OperationUnpackWhole;
	m_pOperations = salamander;
	
	hr = UnpackArchiveWorker(salamander, fileName, targetDir, NULL, pMask);
	
	m_pOperations = NULL;
	m_currentOperation = OperationNone;

	SalamanderGeneral->FreeSalamanderMaskGroup(pMask);

	if (FAILED(hr))
	{
		DisplayPackError(hr);
	}
	else if (delArchiveWhenDone && archiveVolumes != NULL)
	{
		// TODO: Add all archive volumes we were notified about
		//       by the TC plugin through the ChangeVolProc with
		//       PK_VOL_NOTIFY code.
		archiveVolumes->Add(fileName, -2);
	}

	return SUCCEEDED(hr);
}


BOOL WINAPI CPluginInterfaceForArchiver::CanCloseArchive(
	CSalamanderForOperationsAbstract *salamander,
	const char *fileName,
	BOOL force,
	int panel
)
{
	return TRUE;
}


BOOL WINAPI CPluginInterfaceForArchiver::GetCacheInfo(
	char *tempPath,
	BOOL *ownDelete,
	BOOL *cacheCopies
)
{
	// Use default disk cache settings.
	return FALSE;
}


void WINAPI CPluginInterfaceForArchiver::DeleteTmpCopy(const char *fileName, BOOL firstFile)
{
}


BOOL WINAPI CPluginInterfaceForArchiver::PrematureDeleteTmpCopy(HWND parent, int copiesCount)
{
	return FALSE;
}


HRESULT CPluginInterfaceForArchiver::HeaderDataToSalFileData(
	__out CFileData &file,
	__out PTSTR pszPath,
	__in UINT cchPath,
	__in tHeaderDataEx &sHeaderData
)
{
	PCTSTR p;
	PCTSTR pszSlash = NULL;
	PCTSTR pszNamePart;
	int iDot = -1;
	size_t len = 0;

	memset(&file, 0, sizeof(CFileData));

	SalamanderGeneral->SalPathRemoveBackslash(sHeaderData.FileName);

	p = sHeaderData.FileName;
	while (*p)
	{
		if (*p == _T('\\') || *p == _T('/'))
		{
			pszSlash = p;
		}
		else if (*p == _T('.'))
		{
			iDot = (int)(p - sHeaderData.FileName);
		}
		++p;
		++len;
	}

	if (pszSlash)
	{
		iDot -= (int)(pszSlash - sHeaderData.FileName) + 1;
	}

	file.Size.Set(sHeaderData.UnpSize, sHeaderData.UnpSizeHigh);
	file.Attr = ConvertHeaderAttrs(sHeaderData.FileAttr);
	file.Hidden = !!(file.Attr & FILE_ATTRIBUTE_HIDDEN);

	pszNamePart = pszSlash ? (pszSlash + 1) : sHeaderData.FileName;
	if (*pszNamePart == _T('\0') && !(file.Attr & FILE_ATTRIBUTE_DIRECTORY))
	{
		return E_FAIL;
	}

	file.Name = SalamanderGeneral->DupStr(pszNamePart);
	file.NameLen = len - (pszSlash ? (pszSlash - sHeaderData.FileName + 1) : 0);
	file.Ext = file.Name;
	if (iDot >= 0)
	{		
		file.Ext += iDot + 1;
	}
	else
	{
		file.Ext += file.NameLen;
	}
	
	DosDateTimeToFileTime(
		HIWORD(sHeaderData.FileTime),
		LOWORD(sHeaderData.FileTime),
		&file.LastWrite); 

	if (pszSlash)
	{
		StringCchCopyN(pszPath, cchPath, sHeaderData.FileName, pszSlash - sHeaderData.FileName);
	}
	else
	{
		*pszPath = _T('\0');
	}
	
	return S_OK;
}


HRESULT CPluginInterfaceForArchiver::OpenArchive(
	__in LPCTSTR pszArchiveFile,
	__in int nOperation,
	__out CArchiveHandle *&pArchiveHandle
)
{
	HRESULT hr;
	tOpenArchiveData sArchiveData = {0, };
	STRDUP_WITH_FENCE<512>::T sArchiveFileDup(pszArchiveFile);
	HANDLE hArc;
	
	sArchiveData.ArcName = sArchiveFileDup;
	sArchiveData.OpenMode = nOperation;

	hr = g_oTcPackPlugin.OpenArchive(&sArchiveData, &hArc);
	if (SUCCEEDED(hr))
	{
		pArchiveHandle = new CArchiveHandle(this, hArc);
	}
	else
	{
		pArchiveHandle = NULL;
	}

	return hr;
}


HRESULT CPluginInterfaceForArchiver::CloseArchive(CArchiveHandle *pArchiveHandle)
{
	assert(pArchiveHandle != NULL);
	delete pArchiveHandle;
	return S_OK;
}

int __stdcall CPluginInterfaceForArchiver::ChangeVolProc(char *ArcName, int Mode)
{
	UINT uFlags;
	TCHAR szText[512];
	int cchText;
	TCHAR szTitle[128];
	INT_PTR res;

	szText[0] = _T('\0');

	LoadString(GetLangInstance(), IDS_DEFAULTTITLE, szTitle, COUNTOF(szTitle));
	switch (Mode)
	{	
		case PK_VOL_ASK:
		{
			CRequestDlg dlg;
			dlg.SetTitle(szTitle, COUNTOF(szTitle));
			LoadString(GetLangInstance(), IDS_ASKVOLUME, szText, COUNTOF(szText));
			dlg.SetPrompt(szText, COUNTOF(szText));
			dlg.SetInput(ArcName, MAX_PATH);
			//dlg.SetBrowseMode(true);
			res = dlg.DoModal(GetMsgBoxParentHWND());
			return (res == IDOK || res == IDYES) ? 1 : 0;
		}

		case PK_VOL_NOTIFY:
			cchText = LoadString(GetLangInstance(), IDS_NOTIFYVOLUME, szText, COUNTOF(szText));
			uFlags = MB_OK | MB_ICONINFORMATION;
			break;

		default:
			cchText = 0;
			uFlags = MB_OKCANCEL;
	}
	
	if (ArcName != NULL)
	{
		if (cchText > 0)
		{
			StringCchCat(szText, COUNTOF(szText), _T("\r\n"));
		}
		StringCchCat(szText, COUNTOF(szText), ArcName);
	}
	
	res = DoMessageBox(GetMsgBoxParentHWND(), szText, szTitle, uFlags);
	
	return (res == IDOK || res == IDYES) ? 1 : 0;
}


int __stdcall CPluginInterfaceForArchiver::ProcessDataProc(char *FileName, int Size)
{
	int nContinue = 1;
	TCHAR szFormat[128];
	TCHAR szLine[1024];
	
	if (m_currentOperation == OperationPack)
	{
		if (FileName != NULL && _tcscmp(FileName, m_szLine) != 0)
		{
			StringCchCopy(m_szLine, COUNTOF(m_szLine), FileName);
			LoadString(GetLangInstance(), IDS_ADDING, szFormat, COUNTOF(szFormat));
			StringCchPrintf(szLine, COUNTOF(szLine), szFormat, FileName);
			
			m_pOperations->ProgressDialogAddText(szLine, TRUE);
			
			WIN32_FIND_DATA fd;
			HANDLE hFind = FindFirstFile(FileName, &fd);
			if (hFind != INVALID_HANDLE_VALUE)
			{
				m_total2.Set(fd.nFileSizeLow, fd.nFileSizeHigh);
				m_size2.Set(0, 0);
				m_pOperations->ProgressSetTotalSize(m_total2, m_total1);
				FindClose(hFind);
			}
		}

		m_size1 += CQuadWord(Size, 0);
		m_size2 += CQuadWord(Size, 0);
		nContinue = m_pOperations->ProgressSetSize(m_size2, m_size1, TRUE);
		if (!nContinue && !m_bCancelled)
		{
			LoadString(GetLangInstance(), IDS_CANCELLING, szLine, COUNTOF(szLine));
			m_pOperations->ProgressDialogAddText(szLine, FALSE);
			m_bCancelled = true;
		}
	}
	else if (m_currentOperation == OperationDelete)
	{
		if (FileName != NULL && _tcscmp(FileName, m_szLine) != 0)
		{
			StringCchCopy(m_szLine, COUNTOF(m_szLine), FileName);
			LoadString(GetLangInstance(), IDS_REMOVING, szFormat, COUNTOF(szFormat));
			StringCchPrintf(szLine, COUNTOF(szLine), szFormat, FileName);
			
			m_pOperations->ProgressDialogAddText(szLine, TRUE);
			m_size1 += CQuadWord(1, 0);
		}

		nContinue = m_pOperations->ProgressSetSize(m_size1, CQuadWord(-1, -1), TRUE);
		if (!nContinue && !m_bCancelled)
		{
			LoadString(GetLangInstance(), IDS_CANCELLING, szLine, COUNTOF(szLine));
			m_pOperations->ProgressDialogAddText(szLine, FALSE);
			m_bCancelled = true;
		}
	}
	
	return nContinue;
}


CCopyMoveItem * CPluginInterfaceForArchiver::IsInList(
	__in CCopyMoveList &fileList,
	__in LPCTSTR pszNameInArchive
)
{
	POSITION pos = fileList.begin();
	POSITION posend = fileList.end();
	CCopyMoveItem *pItem = NULL;

	while (pos != posend)
	{
		CCopyMoveItem &refItem = fileList.at(pos);
		if (strcmp(pszNameInArchive, refItem.GetRemoteFile()) == 0)
		{
			pItem = &refItem;
			break;
		}
		pos = fileList.next(pos);
	}

	return pItem;
}


void CPluginInterfaceForArchiver::DisplayPackError(HRESULT hr)
{
	int nIdString = 0;
	TCHAR szError[256];
	TCHAR szCaption[64];

	szError[0] = TEXT('\0');
	
	if (SUCCEEDED(hr))
	{
		return;
	}
	
	switch (hr)
	{		
		// +++ start of packer specific error codes +++
	
		case TC_E_END_ARCHIVE:
			nIdString = IDS_ENDARCHIVE;
			break;

		case TC_E_NO_MEMORY:
			nIdString = IDS_OUTOFMEMORY;
			break;

		case TC_E_BAD_DATA:
			nIdString = IDS_BADDATA;
			break;

		case TC_E_BAD_ARCHIVE:
			nIdString = IDS_CRCERROR;

		case TC_E_UNKNOWN_FORMAT:
			nIdString = IDS_UNKFORMAT;
			break;

		case TC_E_OPEN:
			nIdString = IDS_OPENERR;
			break;

		case TC_E_CREATE:
			nIdString = IDS_CREATEERR;
			break;

		case TC_E_CLOSE:
			nIdString = IDS_CLOSEERR;
			break;

		case TC_E_READ:
			nIdString = IDS_READERR;
			break;

		case TC_E_WRITE:
			nIdString = IDS_WRITEERR;
			break;

		case TC_E_SMALL_BUF:
			nIdString = IDS_SMALLBUF;
			break;

		case __HRESULT_FROM_WIN32(ERROR_CANCELLED):
		case TC_E_ABORTED:
			// do not inform user, she knows that she cancelled
			return;

		case TC_E_NO_FILES:
			nIdString = IDS_NOFILES;
			return;

		case TC_E_TOO_MANY_FILES:
			nIdString = IDS_MANYFILES;
			return;

		case TC_E_NOT_SUPPORTED:
			nIdString = IDS_UNSUPPORTEDOP;
			break;

		// --- end of packer specific error codes ---

		case TC_E_EXCEPTION:
			// already displayed from the exception handler
			return;
	}

	if (HRESULT_FACILITY(hr) == FACILITY_WIN32)
	{
		FormatErrorText(hr, szError, COUNTOF(szError));
	}
	else if (nIdString > 0)
	{
		LoadString(GetLangInstance(), nIdString, szError, COUNTOF(szError));
	}
	else
	{
		LoadString(GetLangInstance(), IDS_UNKERROR, szError, COUNTOF(szError));
	}

	LoadString(GetLangInstance(), IDS_DEFAULTTITLE, szCaption, COUNTOF(szCaption));
	DoMessageBox(GetMsgBoxParentHWND(), szError, szCaption, MB_ICONERROR);
}


HRESULT CPluginInterfaceForArchiver::UnpackArchiveWorker(
	CSalamanderForOperationsAbstract *salamander,
	PCTSTR pszArchiveFileName,
	PCTSTR pszDestDir,
	CCopyMoveList *pExtractList,
	CSalamanderMaskGroup *pMask
)
{
	HRESULT hr;
	CArchiveHandle *pArchiveHandle;
	tHeaderDataEx sHeaderData = {0, };
	int nOp;
	TCHAR szDstPath[MAX_PATH];
	TCHAR szSrcPath[MAX_PATH];
	TCHAR szLocalPath[MAX_PATH];
	DWORD cExtracted = 0;
	DWORD dwItemAttr;
	OverwriteAction overwrite = OverwriteAsk;
	
	hr = OpenArchive(pszArchiveFileName, PK_OM_EXTRACT, pArchiveHandle);
	if (SUCCEEDED(hr))
	{
		if (pExtractList)
		{
			salamander->ProgressSetTotalSize(CQuadWord((DWORD)pExtractList->size(), 0), CQuadWord(-1, -1));
		}
		
		while ((hr = g_oTcPackPlugin.ReadHeader(pArchiveHandle->GetArchiveHandle(), &sHeaderData)) == S_OK)
		{
			if (pExtractList)
			{
				CCopyMoveItem *pItem = IsInList(*pExtractList, sHeaderData.FileName);
				if (pItem)
				{
					nOp = PK_EXTRACT;
					StringCchCopy(szLocalPath, COUNTOF(szLocalPath), pItem->GetLocalFile());
					dwItemAttr = pItem->GetAttributes();
				}
				else
				{
					nOp = PK_SKIP;
					szLocalPath[0] = TEXT('\0');
					dwItemAttr = INVALID_FILE_ATTRIBUTES;
				}
			}
			else if (pMask)
			{
				nOp = (pMask->AgreeMasks(sHeaderData.FileName, NULL)) ? PK_EXTRACT : PK_SKIP;
				StringCchCopy(szLocalPath, COUNTOF(szLocalPath), pszDestDir);
				SalamanderGeneral->SalPathAppend(szLocalPath, sHeaderData.FileName, COUNTOF(szLocalPath));
				dwItemAttr = ConvertHeaderAttrs(sHeaderData.FileAttr);
			}
			else
			{
				assert(0);
				nOp = PK_EXTRACT;
			}

			if (nOp == PK_EXTRACT)
			{
				StringCchCopy(szDstPath, COUNTOF(szDstPath), szLocalPath);
				if (!(dwItemAttr & FILE_ATTRIBUTE_DIRECTORY))
				{
					SalamanderGeneral->CutDirectory(szDstPath);
				}

				DWORD attr = GetFileAttributes(szLocalPath);
				if (attr == INVALID_FILE_ATTRIBUTES)
				{
					// file does not exist, go ahead and extract it
				}
				else if (!(attr & FILE_ATTRIBUTE_DIRECTORY))
				{
#if 0
					if (dwAttr & (FILE_ATTRIBUTE_HIDDEN | FILE_ATTRIBUTE_SYSTEM)) {
						// confirm overwritting hidden or system file
					} else if (dwAttr & FILE_ATTRIBUTE_READONLY) {
						// confirm overwritting read only file
						// (if the user allows to overwrite the file,
						// temporary clear the r/o flag, since
						// the common OS routines usually used by the
						// TC plugins (e.g. CopyFile) fail on read
						// only files.

					}
#endif
					
					if (overwrite == OverwriteAsk)
					{
						CFileData file = {0, };
						TCHAR info1[64], info2[64];
						UINT flags;
						TCHAR szArchiveSubPath[MAX_PATH];
						TCHAR szArchivePath[MAX_PATH];

						szArchivePath[0] = TEXT('\0');

						info1[0] = TEXT('\0');
						if (SUCCEEDED(ReadFileData(NULL, szLocalPath, &file, &flags)))
						{
							FormatFileData(&file, info1, COUNTOF(info1), flags);	
						}

						info2[0] = TEXT('\0');
						if (SUCCEEDED(HeaderDataToSalFileData(file, szArchiveSubPath, COUNTOF(szArchiveSubPath), sHeaderData)))
						{
							FormatFileData(&file, info2, COUNTOF(info2), flags);
							StringCchPrintf(szArchivePath, COUNTOF(szArchivePath), pszArchiveFileName);
							SalamanderGeneral->SalPathAppend(szArchivePath, szArchiveSubPath, COUNTOF(szArchivePath));
							SalamanderGeneral->SalPathAppend(szArchivePath, file.Name, COUNTOF(szArchivePath));
							SalamanderGeneral->Free(file.Name);
						}

						int dlgres = SalamanderGeneral->DialogOverwrite(
							SalamanderGeneral->GetMsgBoxParent(),
							BUTTONS_YESALLSKIPCANCEL,
							szLocalPath,
							info1,
							szArchivePath,
							info2);
						if (dlgres == DIALOG_YES) {
							// overwrite this file only
						} else if (dlgres == DIALOG_ALL) {
							// overwrite this file and all others
							overwrite = OverwriteAll;
						} else if (dlgres == DIALOG_SKIP) {
							// skip this file only
							nOp = PK_SKIP;
						} else if (dlgres == DIALOG_SKIPALL) {
							// skip file and all others
							overwrite = OverwriteSkip;
							nOp = PK_SKIP;
						} else if (dlgres == DIALOG_CANCEL) {
							// cancel the operation
							hr = HRESULT_FROM_WIN32(ERROR_CANCELLED);
							break;
						} else {
							assert(0);
						}	
					}
					else if (overwrite == OverwriteAll)
					{
						// overwrite them all
					}
					else if (overwrite == OverwriteSkip)
					{
						// skip them all
						nOp = PK_SKIP;
					}
					else
					{
						assert(0);
					}
				}
				else
				{
					// it already exists, but it's directory!
					hr = HRESULT_FROM_WIN32(ERROR_DIRECTORY);
					break;
				}
				
				//SalamanderGeneral->CheckAndCreateDirectory();
				attr = GetFileAttributes(szDstPath);
				if (attr == INVALID_FILE_ATTRIBUTES)
				{
					int err = SHCreateDirectoryEx(NULL, szDstPath, NULL);
					if (err != NO_ERROR)
					{
						hr = HRESULT_FROM_WIN32(err);
						break;
					}
				}
				else if (!(attr & FILE_ATTRIBUTE_DIRECTORY))
				{
					hr = HRESULT_FROM_WIN32(ERROR_DIRECTORY);
					break;
				}
			}			

			LoadString(GetLangInstance(),
				(nOp == PK_EXTRACT) ? IDS_EXTRACTING : IDS_SKIPPING,
				szSrcPath, COUNTOF(szSrcPath));			

			StringCchPrintf(szDstPath, COUNTOF(szDstPath), szSrcPath, sHeaderData.FileName);
			salamander->ProgressDialogAddText(szDstPath, TRUE);
			if (!salamander->ProgressAddSize(0, TRUE))
			{
				hr = HRESULT_FROM_WIN32(ERROR_CANCELLED);
				break;
			}
			
			hr = g_oTcPackPlugin.ProcessFile(pArchiveHandle->GetArchiveHandle(), nOp, NULL, (nOp != PK_SKIP) ? szLocalPath : NULL);
			if (FAILED(hr))
			{
				break;
			}

			if (nOp == PK_EXTRACT)
			{
				++cExtracted;
				if (pExtractList)
				{
					if (!salamander->ProgressSetSize(CQuadWord(cExtracted, 0), CQuadWord(-1, -1), TRUE))
					{
						hr = HRESULT_FROM_WIN32(ERROR_CANCELLED);
						break;
					}
				}
			}

			memset(&sHeaderData, 0, sizeof(sHeaderData));
		}
		CloseArchive(pArchiveHandle);
	}

	salamander->CloseProgressDialog();

	if (hr == TC_E_END_ARCHIVE)
	{
		hr = S_OK;
	}

	return hr;
}
