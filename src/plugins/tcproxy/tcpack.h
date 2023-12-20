#ifndef _TCPACK_H
#define _TCPACK_H

#pragma once

#include "tcplugin.h"


#define MAKE_TCPACK_HRESULT(e)	MAKE_HRESULT(SEVERITY_ERROR, 0x2003, e)

/// No more files in archive
#define TC_E_END_ARCHIVE	MAKE_TCPACK_HRESULT(E_END_ARCHIVE)

/// Not enough memory
#define TC_E_NO_MEMORY		MAKE_TCPACK_HRESULT(E_NO_MEMORY)

/// Data is bad
#define TC_E_BAD_DATA		MAKE_TCPACK_HRESULT(E_BAD_DATA)

/// CRC error in archive data
#define TC_E_BAD_ARCHIVE	MAKE_TCPACK_HRESULT(E_BAD_ARCHIVE)

/// Archive format unknown
#define TC_E_UNKNOWN_FORMAT	MAKE_TCPACK_HRESULT(E_UNKNOWN_FORMAT)

/// Cannot open existing file
#define TC_E_OPEN		MAKE_TCPACK_HRESULT(E_EOPEN)

/// Cannot create file
#define TC_E_CREATE		MAKE_TCPACK_HRESULT(E_ECREATE)	

/// Error closing file
#define TC_E_CLOSE		MAKE_TCPACK_HRESULT(E_ECLOSE)

/// Error reading from file
#define TC_E_READ		MAKE_TCPACK_HRESULT(E_EREAD)

/// Error writing to file
#define TC_E_WRITE		MAKE_TCPACK_HRESULT(E_EWRITE)

/// Buffer too small
#define TC_E_SMALL_BUF		MAKE_TCPACK_HRESULT(E_SMALL_BUF)

/// Function aborted by user
#define TC_E_ABORTED		MAKE_TCPACK_HRESULT(E_EABORTED)

/// No files found
#define TC_E_NO_FILES		MAKE_TCPACK_HRESULT(E_NO_FILES)

/// Too many files to pack
#define TC_E_TOO_MANY_FILES	MAKE_TCPACK_HRESULT(E_TOO_MANY_FILES)

/// Function not supported
#define TC_E_NOT_SUPPORTED	MAKE_TCPACK_HRESULT(E_NOT_SUPPORTED)


typedef HANDLE (__stdcall * PFN_OpenArchive)(tOpenArchiveData* /*ArchiveData*/);
typedef int (__stdcall * PFN_ReadHeader)(HANDLE hArcData, tHeaderData *HeaderData);
typedef int (__stdcall * PFN_ProcessFile)(HANDLE hArcData, int Operation, char *DestPath, char *DestName);
typedef int (__stdcall * PFN_CloseArchive)(HANDLE hArcData);
typedef int (__stdcall * PFN_PackFiles)(char *PackedFile, char *SubPath, char *SrcPath, char *AddList, int Flags);
typedef int (__stdcall * PFN_DeleteFiles)(char *PackedFile, char *DeleteList);
typedef int (__stdcall * PFN_GetPackerCaps)();
typedef void (__stdcall * PFN_ConfigurePacker)(HWND Parent, HINSTANCE DllInstance);
typedef void (__stdcall * PFN_SetChangeVolProc)(HANDLE hArcData, tChangeVolProc pChangeVolProc1);
typedef void (__stdcall * PFN_SetProcessDataProc)(HANDLE hArcData, tProcessDataProc pProcessDataProc);
typedef int (__stdcall * PFN_StartMemPack)(int Options, char *FileName);
typedef int (__stdcall * PFN_PackToMem)(int hMemPack,char* BufIn,int InLen,int* Taken,char* BufOut,
	int OutLen,int* Written,int SeekBy);
typedef int (__stdcall * PFN_DoneMemPack)(int hMemPack);
typedef BOOL (__stdcall * PFN_CanYouHandleThisFile)(char *FileName);
typedef void (__stdcall * PFN_PackSetDefaultParams)(PackDefaultParamStruct* dps);
typedef int (__stdcall * PFN_ReadHeaderEx)(HANDLE hArcData, tHeaderDataEx *HeaderDataEx);
typedef void (__stdcall * PFN_PkSetCryptCallback)(tPkCryptProc pPkCryptProc,int CryptoNr,int Flags);


struct TCPACKFN {
	// mandatory
	__PFN_ENTRY(OpenArchive)
	__PFN_ENTRY(ReadHeader)
	__PFN_ENTRY(ProcessFile)
	__PFN_ENTRY(CloseArchive)

	// optional
	__PFN_ENTRY(PackFiles)
	__PFN_ENTRY(DeleteFiles)
	__PFN_ENTRY(GetPackerCaps)
	__PFN_ENTRY(ConfigurePacker)
	__PFN_ENTRY(SetChangeVolProc)
	__PFN_ENTRY(SetProcessDataProc)
	__PFN_ENTRY(StartMemPack)
	__PFN_ENTRY(PackToMem)
	__PFN_ENTRY(DoneMemPack)
	__PFN_ENTRY(CanYouHandleThisFile)
	__PFN_ENTRY(PackSetDefaultParams)
	__PFN_ENTRY(ReadHeaderEx)
	__PFN_ENTRY(PkSetCryptCallback)
};

typedef TCPACKFN TCPACKFNW; // TODO


/// Total Commander packer plugin proxy.
class CTcPackPlugin : public TTcPlugin<CTcPackPlugin, TCPACKFN, TCPACKFNW>
{
protected:
	typedef TTcPlugin<CTcPackPlugin, TCPACKFN, TCPACKFNW> _baseClass;

	/// Cached value from GetPackerCaps.
	UINT m_uCaps;

	int TcPackExceptionHandler(DWORD uExceptionCode)
	{
		return TcDefExceptionHandler(uExceptionCode);
	}

	void ShortDataToExData(
		__in const tHeaderData &data,
		__out tHeaderDataEx &exdata);

	/// \brief Crypt callback function for the plugin.
	static int __stdcall CryptProc(
		int CryptoNumber,
		int mode,
		char* ArchiveName,
		char* Password,
		int maxlen
	);

	int CryptGetNr()
	{
		return 4;
	}
	
public:
	/// Contructor.
	CTcPackPlugin();

	/// Destructor.
	~CTcPackPlugin();

	/// \brief Loads the plugin DLL.
	/// \param pszFileName File name of the DLL.
	/// \return If succeeds, return S_OK, otherwise E_xxx code.
	HRESULT Load(LPCTSTR pszFileName);

	/// \brief Unloads the DLL.
	HRESULT Unload();

	/// \brief Initializes the plugin.
	HRESULT Initialize();

	HRESULT OpenArchive(tOpenArchiveData *pArchiveData, HANDLE *phArchive);
	HRESULT CloseArchive(HANDLE hArchive);
	HRESULT ReadHeader(HANDLE hArchive, tHeaderDataEx *pHeaderData);
	HRESULT ProcessFile(HANDLE hArchive, int nOperation, LPCTSTR pszDstPath, LPCTSTR pszDstName);
	HRESULT SetProcessDataProc(HANDLE hArchive, tProcessDataProc pfn);
	HRESULT SetChangeVolProc(HANDLE hArchive, tChangeVolProc pfn);
	HRESULT SetDefaultParams(PackDefaultParamStruct *dps);
	HRESULT SetDefaultParams();
	UINT GetPackerCaps();
	HRESULT PackFiles(PCTSTR pszArchiveFileName, PCTSTR pszArchiveRoot, PTSTR pszSrcPath, PTSTR pszAddList, int nFlags);
	HRESULT DeleteFiles(PCTSTR pszArchiveFileName, PTSTR pszDeleteList);
	HRESULT ConfigurePacker(HWND hwndParent);

	bool NeedsCryptCallback() const
	{
		return m_dll.fn.PkSetCryptCallback != NULL;
	}

	bool NeedsProcessDataProc() const
	{
		return m_dll.fn.SetProcessDataProc != NULL;
	}

	bool NeedsChangeVolProc() const
	{
		return m_dll.fn.SetChangeVolProc != NULL;
	}

	bool GetTitle(__out_ecount_z(cchMax) PTSTR pszTitle, __in int cchMax);
};

#endif // _TCPACK_H
