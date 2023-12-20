#ifndef _SALPLUG_H
#define _SALPLUG_H

#pragma once

#include "coll.h"
#include "detectstrvm.h"
#include "tcdetectstrvm.h"
#include "logwindow.h"
#include "tcfs.h"


#define AS_E_UNKNOWN		MAKE_HRESULT(SEVERITY_ERROR, 0x2002, 1)
#define AS_E_UNCACHED		MAKE_HRESULT(SEVERITY_ERROR, 0x2002, 2)


bool InitPlugin();
void ReleasePlugin();


// element used when traversing remote directories
class CTraverseItem
{
protected:
	CReferencedStringPair *m_pair;
	DWORD m_dwAttr;
	FILETIME m_lastWriteTime;

public:
	CTraverseItem(
		LPCTSTR pszRemote,
		LPCTSTR pszLocal,
		DWORD dwAttr,
		FILETIME lastWriteTime
	)
	{
		m_pair = new CReferencedStringPair(pszRemote, pszLocal);
		m_dwAttr = dwAttr;
		m_lastWriteTime = lastWriteTime;
	}

	CTraverseItem(
		LPCTSTR pszRemote,
		LPCTSTR pszLocal,
		DWORD dwAttr
	)
	{
		m_pair = new CReferencedStringPair(pszRemote, pszLocal);
		m_dwAttr = dwAttr;
		m_lastWriteTime.dwLowDateTime = 0;
		m_lastWriteTime.dwHighDateTime = 0;
	}

	CTraverseItem(const CTraverseItem &item)
	{
		m_pair = item.m_pair;
		m_pair->Reference();
		m_dwAttr = item.m_dwAttr;
		m_lastWriteTime = item.m_lastWriteTime;
	}

	~CTraverseItem()
	{
		m_pair->Dereference();
	}

	LPCTSTR GetRemoteDir() const
	{
		return m_pair->GetS1();
	}

	LPCTSTR GetLocalDir() const
	{
		return m_pair->GetS2();
	}

	DWORD GetAttributes() const
	{
		return m_dwAttr;
	}

	FILETIME GetLastWriteTime() const
	{
		return m_lastWriteTime;
	}
};


// element with information about remote file to copy or move
class CCopyMoveItem
{
protected:
	CReferencedStringPair *m_pair;
	CQuadWord m_size;
	DWORD m_dwAttr;
	FILETIME m_lastWriteTime;
	int m_cchFileNamePart;

public:
	CCopyMoveItem(
		LPCTSTR pszRemote,
		LPCTSTR pszLocal,
		const CQuadWord &size,
		DWORD dwAttr,
		FILETIME lastWriteTime,
		int cchFileNamePart = -1
	)
	{
		m_pair = new CReferencedStringPair(pszRemote, pszLocal);
		m_size = size;
		m_dwAttr = dwAttr;
		m_lastWriteTime = lastWriteTime;
		m_cchFileNamePart = cchFileNamePart;
	}
	
	CCopyMoveItem(const CCopyMoveItem &item)
	{
		m_pair = item.m_pair;
		m_pair->Reference();
		m_size = item.m_size;
		m_dwAttr = item.m_dwAttr;
		m_lastWriteTime = item.m_lastWriteTime;
		m_cchFileNamePart = item.m_cchFileNamePart;
	}
	
	~CCopyMoveItem()
	{
		m_pair->Dereference();
	}

	LPCTSTR GetRemoteFile() const
	{
		return m_pair->GetS1();
	}

	LPCTSTR GetLocalFile() const
	{
		return m_pair->GetS2();
	}

#if 0
	LPCTSTR GetRemoteFileNamePart() const
	{
		assert(m_cchFileNamePart >= 0);
		if (m_cchFileNamePart < 0)
		{
			return NULL;
		}

		int len = _tcslen(GetRemoteFile());
		assert(len <= m_cchFileNamePart);

		return GetRemoteFile() + len - m_cchFileNamePart;
	}
#endif

	int GetFileNamePartLen() const
	{
		return m_cchFileNamePart;
	}

	const CQuadWord& GetSize() const
	{
		return m_size;
	}

	DWORD GetAttributes() const
	{
		return m_dwAttr;
	}

	FILETIME GetLastWriteTime() const
	{
		return m_lastWriteTime;
	}

	static inline bool DeleteComparePredicate(
		const CCopyMoveItem &left,
		const CCopyMoveItem &right
	)
	{
		size_t iLen = 0;
		LPCSTR lpszIter1 = left.m_pair->GetS1();
		LPCSTR lpszIter2 = right.m_pair->GetS1();

		for (;;)
		{
			/* Update len */
			if ((!*lpszIter1 || *lpszIter1 == '\\') &&
				(!*lpszIter2 || *lpszIter2 == '\\'))
				iLen = lpszIter1 - left.m_pair->GetS1(); /* Common to this point */

			if (!*lpszIter1 || (tolower(*lpszIter1) != tolower(*lpszIter2)))
				break; /* Strings differ at this point */

			lpszIter1++;
			lpszIter2++;
		}

		bool res = iLen == _tcslen(left.m_pair->GetS1());
		TRACE_I("DeleteComparePredicate(" << left.m_pair->GetS1() << ", " << right.m_pair->GetS1() << ") = " << res);

		return res;
	}
};


class CCopyMoveList : public ListT<CCopyMoveItem>
{
public:

};


class CDirectoryCacheEntry
{
protected:
	CCaseInsensitiveReferencedString *m_pName;
	HRESULT m_hrExistence;
	DWORD m_dwAttr;

public:
	CDirectoryCacheEntry(LPCTSTR pszName, HRESULT hrExistence)
	{
		m_pName = new CCaseInsensitiveReferencedString(pszName);
		m_hrExistence = hrExistence;
	}

	CDirectoryCacheEntry(const TCHAR *pchName, size_t cchName,
		HRESULT hrExistence)
	{
		m_pName = new CCaseInsensitiveReferencedString(pchName, cchName);
		m_hrExistence = hrExistence;
	}

	CDirectoryCacheEntry(const CDirectoryCacheEntry &item)
	{
		m_pName = item.m_pName;
		m_pName->Reference();
		m_hrExistence = item.m_hrExistence;
	}  

	~CDirectoryCacheEntry()
	{
		m_pName->Dereference();
	}

	bool Exists() const
	{
		return m_hrExistence == S_OK;
	}

	HRESULT GetExistenceStatus() const
	{
		return m_hrExistence;
	}

	LPCTSTR GetName() const
	{
		return m_pName->GetS();
	}

	void UpdateExistence(HRESULT hr)
	{
		m_hrExistence = hr;
	}

	bool operator < (LPCTSTR pszDirectory) const
	{
		return m_pName->operator < (pszDirectory);
	}

	bool operator < (const CDirectoryCacheEntry &item) const
	{
		return m_pName->operator < (item.GetName());
	}

	int Compare(LPCTSTR pszDirectory) const
	{
		return m_pName->Compare(pszDirectory);
	}

	int Compare(const TCHAR *psDirectory, size_t len) const
	{
		return m_pName->Compare(psDirectory, len);
	}
};


/// Caches existence of remote directories.
class CDirectoryCache
{
protected:
	TreeT<CDirectoryCacheEntry> m_tree;
	
	/// Saves the path into the cache.
	HRESULT PushPath(LPCTSTR pszPath, DWORD dwAttributes,
		HRESULT hrExistance);

	/// Saves directory info into the cache with the given existence status.
	HRESULT PushDirectory(LPCTSTR pszDirectory, HRESULT hrExistance);

	/// Actually touches the remote directory.
	/// \return Returns S_OK if the remote directory exists,
	///         S_FALSE if it does not. It returns E_xxx
	///         code if there was some error.
	HRESULT TouchRemoteDirectory(LPCTSTR pszDirectory);

	POSITION FindBetweenSiblings(POSITION pos, LPCTSTR pszPart, int len = -1);

	HRESULT WalkTreeAndCacheIt(LPCTSTR pszRoot, POSITION pos);

#ifdef _DEBUG
	void PrintTree(int indent, POSITION pos);
#endif
public:
	/// Flushes the cache.
	void Flush()
	{
		m_tree.clear();
	}

	/// Determines, whether the remote directory exists. 
	/// \param pszDirectory Path to remote directory.
	/// \return Returns S_OK if the directory exists,
	///         S_FALSE if if does not. It returns E_xxx
	///         code if there was some error.
	HRESULT DirectoryExists(LPCTSTR pszDirectory);

	/// Determines, whether the remote directory exists.
	/// \param pszPath Remote path. This can be either the directory,
	///        if dwAttributes contains FILE_ATTRIBUTE_DIRECTORY,
	///        or file path.
	/// \param dwAttributes Combination of FILE_ATTRIBUTE_xxx values.
	/// \return Returns S_OK if the directory exists,
	///         S_FALSE if if does not. It returns E_xxx
	///         code if there was some error.
	HRESULT DirectoryExists(LPCTSTR pszPath, DWORD dwAttributes);

	HRESULT DirectoryExistsModifyInPlace(LPTSTR pszPath, DWORD dwAttributes);

	/// Precaches from the copy/move list.
	/// \param list The copy/move list to traverse and fill the cache
	///        info from
	/// \return Returns S_OK if the precaching succeeded, E_xxx otherwise. 
	HRESULT PreCache(const CCopyMoveList &list);

#ifdef _DEBUG
	void Dump();
#endif

	/// Searches the cache for the directory.
	HANDLE LookupDirectory(LPCTSTR pszDirectory);

	HANDLE ParentDirecty(HANDLE hDir)
	{
		return m_tree.parent((POSITION)hDir);
	}

	HRESULT DirectoryExists(HANDLE hDir)
	{
		return m_tree.at((POSITION)hDir).GetExistenceStatus();
	}

	LPCTSTR GetDirectoryPath(HANDLE hDir, LPTSTR pszPath, size_t cchPath);

	/// Returns handle to the first nonexistent directory of the query path.
	/// \param pszDirQuery Directory path to query.

	/// \return Returns handle to the most upper directory, that does not
	///         exist. The return value is NULL if the entire directory
	///         path exists or if there was an error (i.e. the directory
	///         path is not cached).
	HANDLE FirstNonExistentDirectory(LPCTSTR pszDirQuery,
		int *cNonExistentLevels = NULL, HRESULT *hr = NULL);

	void UpdateDirectoryStatus(HANDLE hDir, HRESULT hrExistence,
		bool bRecursive);
};


class CPluginInterfaceForFS : public CPluginInterfaceForFSAbstract
{
protected:
	int m_cActiveFS;  // pocet aktivnich FS interfacu (jen pro kontrolu dealokace)

public:
	CPluginInterfaceForFS()
	{
		m_cActiveFS = 0;
	}
	
	int GetActiveFSCount()
	{
		return m_cActiveFS;
	}

	virtual CPluginFSInterfaceAbstract * WINAPI OpenFS(const char *fsName, int fsNameIndex);
	
	virtual void WINAPI CloseFS(CPluginFSInterfaceAbstract *fs);

	virtual void WINAPI ExecuteChangeDriveMenuItem(int panel);
	
	virtual BOOL WINAPI ChangeDriveMenuItemContextMenu(HWND parent, int panel, int x, int y,
                CPluginFSInterfaceAbstract *pluginFS,
                const char *pluginFSName, int pluginFSNameIndex,
                BOOL isDetachedFS, BOOL &refreshMenu,
                BOOL &closeMenu, int &postCmd, void *&postCmdParam);
	
	virtual void WINAPI ExecuteChangeDrivePostCommand(int panel, int postCmd, void *postCmdParam);	

	virtual void WINAPI ExecuteOnFS(int panel, CPluginFSInterfaceAbstract *pluginFS,
		const char *pluginFSName, int pluginFSNameIndex,
		CFileData &file, int isDir);
	
	virtual BOOL WINAPI DisconnectFS(HWND parent, BOOL isInPanel, int panel,
		CPluginFSInterfaceAbstract *pluginFS,
		const char *pluginFSName, int pluginFSNameIndex);

	virtual void WINAPI ConvertPathToInternal(const char *fsName, int fsNameIndex,
		char *fsUserPart) {}
	
	virtual void WINAPI ConvertPathToExternal(const char *fsName, int fsNameIndex,
			char *fsUserPart) {}

	virtual void WINAPI EnsureShareExistsOnServer(int panel, const char *server, const char *share) {}
};


class CArchiveHandle
{
private:
	HANDLE m_hArc;
	struct ThisCallThunk *m_pProcessDataProcThunk;
	struct ThisCallThunk *m_pChangeVolProcThunk;
	class CTcPackPlugin &m_tcPacker;
	class CPluginInterfaceForArchiver &m_chief;

	CArchiveHandle(const CArchiveHandle &);

	int __thiscall ChangeVolProcThunkTarget(char *ArcName, int Mode);
	int __thiscall ProcessDataProcThunkTarget(char *FileName, int Size);


	typedef int(__thiscall CArchiveHandle::*PFN_ChangeVolProcThunkTarget)(char *ArcName, int Mode);
	typedef int(__thiscall CArchiveHandle::*PFN_ProcessDataProcThunkTarget)(char *FileName, int Mode);

public:
	CArchiveHandle(class CPluginInterfaceForArchiver *pChief, HANDLE hArc);
	~CArchiveHandle();

	HANDLE GetArchiveHandle() const
	{
		return m_hArc;
	}
};


class CPluginInterfaceForArchiver : public CPluginInterfaceForArchiverAbstract
{
protected:
	enum Operation
	{
		OperationNone,
		OperationListing,
		OperationUnpackPanel,
		OperationUnpackOne,
		OperationUnpackWhole,
		OperationPack,
		OperationDelete
	};
	
	static CSalamanderForOperationsAbstract *m_pOperations;
	static Operation m_currentOperation;
	static CQuadWord m_total1;
	static CQuadWord m_total2;
	static CQuadWord m_size1;
	static CQuadWord m_size2;
	static TCHAR m_szLine[1024];
	static bool m_bCancelled;
	
	static HRESULT HeaderDataToSalFileData(
		__out CFileData &file,
		__out PTSTR pszPath,
		__in UINT cchPath,
		__in tHeaderDataEx &sHeaderData);

	HRESULT OpenArchive(
		__in LPCTSTR pszArchiveFile,
		__in int nOperation,
		__out CArchiveHandle *&hArchive);

	HRESULT CloseArchive(__in CArchiveHandle *hArchive);

	static int __stdcall ChangeVolProc(char *ArcName, int Mode);
	static int __stdcall ProcessDataProc(char *FileName, int Size);
	friend class CArchiveHandle;

	CCopyMoveItem * CPluginInterfaceForArchiver::IsInList(
		__in CCopyMoveList &fileList,
		__in LPCTSTR pszNameInArchive);

	static void DisplayPackError(HRESULT hr);

	HRESULT UnpackArchiveWorker(
		CSalamanderForOperationsAbstract *salamander,
		PCTSTR pszArchiveFileName,
		PCTSTR pszDestDir,
		__in_opt CCopyMoveList *pExtractList,
		__in_opt CSalamanderMaskGroup *pMask);

	static inline DWORD ConvertHeaderAttrs(DWORD attr)
	{
		if (attr == 0x3F)
			return FILE_ATTRIBUTE_NORMAL;
			
		return (attr & ~8);
	}

public:	
	CPluginInterfaceForArchiver();
	~CPluginInterfaceForArchiver();
	
	virtual BOOL WINAPI ListArchive(CSalamanderForOperationsAbstract *salamander, const char *fileName,
		CSalamanderDirectoryAbstract *dir,
		CPluginDataInterfaceAbstract *&pluginData);

	virtual BOOL WINAPI UnpackArchive(CSalamanderForOperationsAbstract *salamander, const char *fileName,
		CPluginDataInterfaceAbstract *pluginData, const char *targetDir,
		const char *archiveRoot, SalEnumSelection next,
		void *nextParam);

	virtual BOOL WINAPI UnpackOneFile(CSalamanderForOperationsAbstract *salamander, const char *fileName,
		CPluginDataInterfaceAbstract *pluginData, const char *nameInArchive,
		const CFileData *fileData, const char *targetDir,
		const char *newFileName, BOOL *renamingNotSupported);

	virtual BOOL WINAPI PackToArchive(CSalamanderForOperationsAbstract *salamander, const char *fileName,
		const char *archiveRoot, BOOL move, const char *sourcePath,
		SalEnumSelection2 next, void *nextParam);

	virtual BOOL WINAPI DeleteFromArchive(CSalamanderForOperationsAbstract *salamander, const char *fileName,
		CPluginDataInterfaceAbstract *pluginData, const char *archiveRoot,
		SalEnumSelection next, void *nextParam);

	virtual BOOL WINAPI UnpackWholeArchive(CSalamanderForOperationsAbstract *salamander, const char *fileName,
		const char *mask, const char *targetDir, BOOL delArchiveWhenDone,
		CDynamicString *archiveVolumes);

	virtual BOOL WINAPI CanCloseArchive(CSalamanderForOperationsAbstract *salamander, const char *fileName,
		BOOL force, int panel);

	virtual BOOL WINAPI GetCacheInfo(char *tempPath, BOOL *ownDelete, BOOL *cacheCopies);

	virtual void WINAPI DeleteTmpCopy(const char *fileName, BOOL firstFile);

	virtual BOOL WINAPI PrematureDeleteTmpCopy(HWND parent, int copiesCount);
};


class CPluginInterfaceForViewer : public CPluginInterfaceForViewerAbstract
{
protected:
	enum DetectVmState
	{
		/// Did not tried to retrieve the detect string yet.
		DetectNotTried,

		/// The TC plugin does not provide a detect string.
		DetectNotAvail,

		/// Failed to retrieve a detect string.
		DetectAddonError,

		/// The detect string is empty.
		DetectEmpty,

		/// The detect string failed to parse.
		DetectParseError,
		
		/// The detect string failed to compile.
		DetectCompileError,

		/// The bytecode is available.
		DetectOk,
	};

	DetectVmState m_detectVmState;
	DetectString::ByteCode m_detectByteCode;

	void CheckDetectString();

public:
	CPluginInterfaceForViewer();
	~CPluginInterfaceForViewer();
	
	virtual BOOL WINAPI ViewFile(const char *name, int left, int top, int width, int height,
                                 UINT showCmd, BOOL alwaysOnTop, BOOL returnLock, HANDLE *lock,
                                 BOOL *lockOwner, CSalamanderPluginViewerData *viewerData,
                                 int enumFilesSourceUID, int enumFilesCurrentIndex);

	virtual BOOL WINAPI CanViewFile(const char *name);
};


class CPluginInterface : public CPluginInterfaceAbstract
{
public:
	virtual void WINAPI About(HWND parent);

	virtual BOOL WINAPI Release(HWND parent, BOOL force);

	virtual void WINAPI LoadConfiguration(HWND parent, HKEY regKey, CSalamanderRegistryAbstract *registry);
	virtual void WINAPI SaveConfiguration(HWND parent, HKEY regKey, CSalamanderRegistryAbstract *registry);
	virtual void WINAPI Configuration(HWND parent);

	virtual void WINAPI Connect(HWND parent, CSalamanderConnectAbstract *salamander);

	virtual void WINAPI ReleasePluginDataInterface(CPluginDataInterfaceAbstract *pluginData);

	virtual CPluginInterfaceForArchiverAbstract * WINAPI GetInterfaceForArchiver();
	virtual CPluginInterfaceForViewerAbstract * WINAPI GetInterfaceForViewer();
	virtual CPluginInterfaceForMenuExtAbstract * WINAPI GetInterfaceForMenuExt();
	virtual CPluginInterfaceForFSAbstract * WINAPI GetInterfaceForFS();
	virtual CPluginInterfaceForThumbLoaderAbstract * WINAPI GetInterfaceForThumbLoader();

	virtual void WINAPI Event(int event, DWORD param);
	virtual void WINAPI ClearHistory(HWND parent);
	virtual void WINAPI AcceptChangeOnPathNotification(const char *path, BOOL includingSubdirs) {}
	virtual BOOL WINAPI UninstallUnregisteredComponents(HWND parent, char *componentsDescr, BOOL *uninstallSPL,
                                                        BOOL *uninstallLangDir, const char *pluginDir,
                                                        CDynamicString *deleteFileList)
	{
		return FALSE;
	}

	virtual void WINAPI PasswordManagerEvent(HWND parent, int event) {};
};


enum OverwriteAction
{
	OverwriteAsk,
	OverwriteAll,
	OverwriteSkip
};

class CPluginFSInterface : public CPluginFSInterfaceAbstract, protected CTcFsPluginEvents
{
protected:
	TCHAR m_szPath[MAX_PATH];      // aktualni cesta
	bool m_bPathError;           // TRUE pokud se nepovedla ListCurrentPath (path error), bude se volat ChangePath
	bool m_bFatalError;          // TRUE pokud se nepovedla ListCurrentPath (fatal error), bude se volat ChangePath
	//CTopIndexMem TopIndexMem; // pamet top-indexu pro ExecuteOnFS()
	bool m_bCalledFromDisconnectDialog; // TRUE = user chce disconnectnout toto FS z Disconnect dialogu (klavesa F12)
	bool m_bTraverseFailed; // failed to traverse the remote directory

	CLogWindow m_oLogWindow;

	static void MakeFileNameValid(__inout_z LPTSTR pszFileName);
	static bool IsValidFileNameChar(__in TCHAR ch);

	enum OpListMode
	{
		OpListCopyMove,
		OpListDelete,
	};
	
	HRESULT CreateOpList(
		int panel,
		int selectedFiles,
		int selectedDirs,
		PCTSTR targetPath,
		OpListMode mode,
		CCopyMoveList &fileList);


	HRESULT SafeTcGetSingleFile(
		LPCTSTR pszRemoteName,
		LPCTSTR pszLocalName,
		UINT uFlags,
		const CFileData &file
	);

	HRESULT TraverseDirectories(
		LPCTSTR pszRemoteDir,
		LPCTSTR pszLocalDir,
		CCopyMoveList &fileList,
		bool bUsesWaitWindow,
		OpListMode mode
	);

	static HRESULT CopyItemToFileData(
		const CCopyMoveItem &item,
		__out CFileData *pFile,
		__out_opt UINT *puValidMask);


	// CTcFsPluginEvents
	virtual void OnTcFsConnect(LPCTSTR pszPath);
	virtual void OnTcFsDisconnect();
	virtual void OnTcFsDetails(LPCTSTR pszDetails);
	virtual void OnTcFsTransferComplete(LPCTSTR pszSource, LPCTSTR pszDestination);
	virtual void OnTcFsConnectComplete();
	virtual void OnTcFsError(LPCTSTR pszError);
	virtual void OnTcFsOperationComplete(LPCTSTR pszDetails);
	virtual void OnTcFsLog(UINT uMsgType, LPCTSTR pszMessage);

public:
	CPluginFSInterface();
	~CPluginFSInterface();

	void CalledFromDisconnectDialog()
	{
		m_bCalledFromDisconnectDialog = true;
	}

	void ResetCalledFromDisconnectDialog()
	{
		m_bCalledFromDisconnectDialog = false;
	}

	LPCTSTR GetPath() const
	{
		return m_szPath;
	}

	HRESULT SafeTcGetSingleFileToCache(
		LPCTSTR pszRemoteName,
		LPTSTR pszLocalName,
		size_t cchLocalName,
		UINT uFlags,
		const CFileData &file
	);

	/// \brief Copies or moves files from list from remote plugin to local
	///        filesystem.
	/// \param fileList List of files to copy. Items are removed from
	///        the list as they are copied. If everything goes well
	///        the list is empty when the method returns.
	/// \param bCopy True to copy the files or false to move the files.
	HRESULT SafeCopyFromFSByList(CCopyMoveList &fileList, bool bCopy);
	
	/// \brief Copies or moves files from list from local filesystem
	///        to remote plugin.
	/// \param fileList List of files to copy. Items are removed from
	///        the list as they are copied. If everything goes well
	///        the list is empty when the method returns.
	/// \param bCopy True to copy the files or false to move the files.
	HRESULT SafeCopyToFSByList(CCopyMoveList &fileList, bool bCopy);

	static HRESULT CreateRemoteDirectoryStructure(
		CDirectoryCache &cache,
		LPCTSTR pszDirectory
	);


	/* CPluginFSInterfaceAbstract */

	virtual BOOL WINAPI GetCurrentPath(char *userPart);
	virtual BOOL WINAPI GetFullName(CFileData &file, int isDir, char *buf, int bufSize);
	virtual BOOL WINAPI GetFullFSPath(HWND parent, const char *fsName, char *path, int pathSize, BOOL &success);
	virtual BOOL WINAPI GetRootPath(char *userPart);

	virtual BOOL WINAPI IsCurrentPath(int currentFSNameIndex, int fsNameIndex, const char *userPart);
	virtual BOOL WINAPI IsOurPath(int currentFSNameIndex, int fsNameIndex, const char *userPart);

	virtual BOOL WINAPI ChangePath(int currentFSNameIndex, char *fsName, int fsNameIndex, const char *userPart,
		char *cutFileName, BOOL *pathWasCut, BOOL forceRefresh, int mode);
	virtual BOOL WINAPI ListCurrentPath(CSalamanderDirectoryAbstract *dir,
		CPluginDataInterfaceAbstract *&pluginData,
		int &iconsType, BOOL forceRefresh);

	virtual BOOL WINAPI TryCloseOrDetach(BOOL forceClose, BOOL canDetach, BOOL &detach, int reason);

	virtual void WINAPI Event(int event, DWORD param);

	virtual void WINAPI ReleaseObject(HWND parent);

	virtual DWORD WINAPI GetSupportedServices();

	virtual BOOL WINAPI GetChangeDriveOrDisconnectItem(const char *fsName, char *&title, HICON &icon, BOOL &destroyIcon);
	virtual HICON WINAPI GetFSIcon(BOOL &destroyIcon);
	virtual void WINAPI GetDropEffect(const char *srcFSPath, const char *tgtFSPath,
		DWORD allowedEffects, DWORD keyState,
		DWORD *dropEffect);
	virtual void WINAPI GetFSFreeSpace(CQuadWord *retValue);
	virtual BOOL WINAPI GetNextDirectoryLineHotPath(const char *text, int pathLen, int &offset);
	virtual void WINAPI CompleteDirectoryLineHotPath(char *path, int pathBufSize) {}
	virtual BOOL WINAPI GetPathForMainWindowTitle(const char *fsName, int mode, char *buf, int bufSize) {return FALSE;}
	virtual void WINAPI ShowInfoDialog(const char *fsName, HWND parent);
	virtual BOOL WINAPI ExecuteCommandLine(HWND parent, char *command, int &selFrom, int &selTo);
	virtual BOOL WINAPI QuickRename(const char *fsName, int mode, HWND parent, CFileData &file, BOOL isDir,
		char *newName, BOOL &cancel);
	virtual void WINAPI AcceptChangeOnPathNotification(const char *fsName, const char *path, BOOL includingSubdirs);
	virtual BOOL WINAPI CreateDir(const char *fsName, int mode, HWND parent, char *newName, BOOL &cancel);
	virtual void WINAPI ViewFile(const char *fsName, HWND parent,
		CSalamanderForViewFileOnFSAbstract *salamander,
		CFileData &file);
	virtual BOOL WINAPI Delete(const char *fsName, int mode, HWND parent, int panel,
		int selectedFiles, int selectedDirs, BOOL &cancelOrError);
	virtual BOOL WINAPI CopyOrMoveFromFS(BOOL copy, int mode, const char *fsName, HWND parent,
		int panel, int selectedFiles, int selectedDirs,
		char *targetPath, BOOL &operationMask,
		BOOL &cancelOrHandlePath, HWND dropTarget);
	virtual BOOL WINAPI CopyOrMoveFromDiskToFS(BOOL copy, int mode, const char *fsName, HWND parent,
		const char *sourcePath, SalEnumSelection2 next,
		void *nextParam, int sourceFiles, int sourceDirs,
		char *targetPath, BOOL *invalidPathOrCancel);
	virtual BOOL WINAPI ChangeAttributes(const char *fsName, HWND parent, int panel,
		int selectedFiles, int selectedDirs);
	virtual void WINAPI ShowProperties(const char *fsName, HWND parent, int panel,
		int selectedFiles, int selectedDirs);
	virtual void WINAPI ContextMenu(const char *fsName, HWND parent, int menuX, int menuY, int type,
		int panel, int selectedFiles, int selectedDirs);
	virtual BOOL WINAPI HandleMenuMsg(UINT uMsg, WPARAM wParam, LPARAM lParam, LRESULT *plResult) {return FALSE;}

	virtual BOOL WINAPI OpenFindDialog(const char *fsName, int panel) {return FALSE;}
	virtual void WINAPI OpenActiveFolder(const char *fsName, HWND parent) {}
	virtual void WINAPI GetAllowedDropEffects(int mode, const char *tgtFSPath, DWORD *allowedEffects) {}
	virtual BOOL WINAPI GetNoItemsInPanelText(char *textBuf, int textBufSize) {return FALSE;}
	virtual void WINAPI ShowSecurityInfo(HWND parent) {}
};


class CPluginFSDataInterface : public CPluginDataInterfaceAbstract
{
protected:
	TCHAR m_szPath[MAX_PATH];   // buffer pro plne jmeno souboru/adresare pouzivane pri nacitani ikon
	LPTSTR m_pszNamePart;       // ukazatel do Path za posledni backslash cesty (na jmeno)

	HRESULT ExtractCustomIcon(
		LPCTSTR pszPath,
		UINT uFlags,
		HICON *phIcon);

	/// Called to determine icon index for the simple icon.
	static int WINAPI PluginSimpleIconCallback();
public:
	CPluginFSDataInterface(LPCTSTR pszPath);
	~CPluginFSDataInterface();

	virtual BOOL WINAPI CallReleaseForFiles();
	virtual BOOL WINAPI CallReleaseForDirs();

	virtual void WINAPI ReleasePluginData(CFileData &file, BOOL isDir);

	virtual void WINAPI GetFileDataForUpDir(const char *archivePath, CFileData &upDir);
	virtual BOOL WINAPI GetFileDataForNewDir(const char *dirName, CFileData &dir);

	virtual HIMAGELIST WINAPI GetSimplePluginIcons(int iconSize);
	virtual BOOL WINAPI HasSimplePluginIcon(CFileData &file, BOOL isDir);
	virtual HICON WINAPI GetPluginIcon(const CFileData *file, int iconSize, BOOL &destroyIcon);

	virtual int WINAPI CompareFilesFromFS(const CFileData *file1, const CFileData *file2);

	virtual void WINAPI SetupView(BOOL leftPanel, CSalamanderViewAbstract *view, const char *archivePath,
		const CFileData *upperDir);
	virtual void WINAPI ColumnFixedWidthShouldChange(BOOL leftPanel, const CColumn *column, int newFixedWidth);
	virtual void WINAPI ColumnWidthWasChanged(BOOL leftPanel, const CColumn *column, int newWidth);

	virtual BOOL WINAPI GetInfoLineContent(int panel, const CFileData *file, BOOL isDir, int selectedFiles,
		int selectedDirs, BOOL displaySize, const CQuadWord &selectedSize,
		char *buffer, DWORD *hotTexts, int &hotTextsCount);

	virtual BOOL WINAPI CanBeCopiedToClipboard();

	virtual BOOL WINAPI GetByteSize(const CFileData *file, BOOL isDir, CQuadWord *size);
	virtual BOOL WINAPI GetLastWriteDate(const CFileData *file, BOOL isDir, SYSTEMTIME *date);
	virtual BOOL WINAPI GetLastWriteTime(const CFileData *file, BOOL isDir, SYSTEMTIME *time);
};

#endif // _SALPLUG_H
