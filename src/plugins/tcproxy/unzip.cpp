#include "precomp.h"
#include "resource.h"
#include "globals.h"
#include "salplug.h"
#include "spl_zlib.h"
#include "lang\lang.rh"
#include "utils.h"


static const DWORD ZIP_FILE_SIGNATURE = 0x04034b50;
static const DWORD CENTRAL_DIR_SIGNATURE = 0x02014b50;

enum ZIP_FILE_FLAGS
{
	ZIP_FLAG_ENCRYPTED = 1,
	ZIP_FLAG_DATADESCRIPTOR = 8
};

enum ZIP_METHODS
{
	ZIP_METHOD_STORE = 0,
	ZIP_METHOD_DEFLATE = 8
};


#include <pshpack1.h>

struct PKZIP_FILE_HEADER
{
	DWORD Signature;
	WORD Version;
	WORD Flags;
	WORD Method;
	WORD Time;
	WORD Date;
	DWORD Crc;
	DWORD CompressedSize;
	DWORD UncompressedSize;
	WORD FileNameLen;
	WORD ExtraLen;
};

#include <poppack.h>


static bool CheckElevation(PCTSTR pszFileName)
{
	OSVERSIONINFO ver;

	ver.dwOSVersionInfoSize = sizeof(ver);
	GetVersionEx(&ver);

	if (ver.dwMajorVersion < 6)
	{
		// not on Vista+
		return false;
	}

#if 0
	BYTE secDescrRaw[1024];
	SECURITY_IDENTIFICATION secInfo;
	PSECURITY_DESCRIPTOR *secDescr;
	DWORD len, reqLen;

	secInfo = DACL_SECURITY_INFORMATION |
		GROUP_SECURITY_INFORMATION |
		OWNER_SECURITY_INFORMATION |
		LABEL_SECURITY_INFORMATION ;

	secDescr = (PSECURITY_DESCRIPTOR)secDescrRaw;
	len = sizeof(secDescrRaw);
	if (!GetFileSecurity(pszFileName, secInfo, secDescr, len, &reqLen))
	{
		return false;
	}
#endif

	MSGBOXEX_PARAMS msgbox = {0, };
	TCHAR szMessage[256];
	TCHAR szBtnNames[64];
	msgbox.HParent = GetMsgBoxParentHWND();
	msgbox.Caption = GetMsgBoxCaption();
	msgbox.Flags = MSGBOXEX_OKCANCEL | MSGBOXEX_ICONHAND;
	if (ver.dwMajorVersion >= 6)
	{
		msgbox.Flags |= MSGBOXEX_SHIELDONDEFBTN;
	}
	LoadString(GetLangInstance(), IDS_RUNELEVATED, szMessage, COUNTOF(szMessage));
	msgbox.Text = szMessage;
	LoadString(GetLangInstance(), IDS_RUNBUTTONS, szBtnNames, COUNTOF(szBtnNames));
	msgbox.AliasBtnNames = szBtnNames;
	int dlgres = SalamanderGeneral->SalMessageBoxEx(&msgbox);
	if (dlgres != DIALOG_OK)
	{
		return false;
	}

	TCHAR szModuleName[MAX_PATH];
	GetModuleFileName(NULL, szModuleName, MAX_PATH);

	SHELLEXECUTEINFO sei = {0, };
	sei.cbSize          = sizeof(SHELLEXECUTEINFOW);
	sei.hwnd            = GetMsgBoxParentHWND();
	sei.fMask           = SEE_MASK_FLAG_DDEWAIT | SEE_MASK_FLAG_NO_UI;
	sei.lpVerb          = TEXT("runas");
	sei.lpFile          = szModuleName;
	sei.nShow           = SW_SHOWNORMAL;
	sei.lpParameters    = TEXT("-I 1 -T \"INSTALL TCPROXY\"");
	if (!ShellExecuteEx(&sei))
	{
		SalamanderGeneral->GetErrorText(GetLastError(),
			szMessage, COUNTOF(szMessage));
		SalamanderGeneral->SalMessageBox(GetMsgBoxParentHWND(),
			szMessage, GetMsgBoxCaption(), MB_OK | MB_ICONERROR);		
		return false;
	}

	return true;
}


static HRESULT InflateInit(
	__in CSalamanderZLIBAbstract *zlib,
	__out CSalZLIB *zctx
)
{
	HRESULT hr = E_NOTIMPL;
	int res;

	memset(zctx, 0, sizeof(CSalZLIB));

	res = zlib->InflateInit2(zctx, -15);
	if (res == SAL_Z_OK)
	{
		hr = S_OK;
	}
	else
	{
		TRACE_E("InflateInit2() failed with code " << res);
		hr = E_FAIL;
	}
	
	return hr;
}


static HRESULT CheckDataDescriptor(
	__in HANDLE hZipFile,
	__in const PKZIP_FILE_HEADER &fileHeader,
	__in const CSalZLIB *zctx,
	__in DWORD crc
)
{	
	if (zctx != NULL)
	{
		assert(zctx->total_in == fileHeader.CompressedSize);
		assert(zctx->total_out == fileHeader.UncompressedSize);
		assert(crc == fileHeader.Crc);
	}

	return S_OK;
}
		

static HRESULT InflateFile(
	__in HANDLE hZipFile,
	__in const PKZIP_FILE_HEADER &fileHeader,
	__in_z PCTSTR pszDstFileName
)
{
	CSalamanderZLIBAbstract *zlib = SalamanderGeneral->GetSalamanderZLIB();
	CSalZLIB zctx;
	int res;
	HANDLE hDstFile;
	DWORD dwError;
	DWORD dwTransfered;
	DWORD dwRemaining;
	DWORD dwToRead;
	HRESULT hr = S_OK;
	DWORD dwWrittenTotal = 0;
	void *compressed;
	void *uncompressed;
	DWORD crc = 0;
	static const DWORD bufferSize = 16384;
	DWORD dwToWrite;

	hDstFile = CreateFile(pszDstFileName, GENERIC_WRITE, FILE_SHARE_READ, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
	if (hDstFile == INVALID_HANDLE_VALUE)
	{
		dwError = GetLastError();
		if (dwError == ERROR_ACCESS_DENIED && CheckElevation(pszDstFileName))
		{
			// Pretend that no suitable plugin is available.
			return HRESULT_FROM_WIN32(ERROR_FILE_NOT_FOUND);
		}
		else
		{
			TRACE_E("Failed to create file " << pszDstFileName << ", error " << dwError);
			return HRESULT_FROM_WIN32(dwError);
		}
	}

	compressed = malloc(bufferSize);
	uncompressed = malloc(bufferSize);

	hr = InflateInit(zlib, &zctx);
	if (FAILED(hr))
	{
		CloseHandle(hDstFile);
		DeleteFile(pszDstFileName);
		free(compressed);
		free(uncompressed);
		return hr;
	}

	dwRemaining = fileHeader.CompressedSize;
	while (dwRemaining > 0)
	{
		dwToRead = 0;
		int flush = 0;
		
		if (zctx.avail_in == 0)
		{
			dwToRead = min(dwRemaining, bufferSize);
			if (!ReadFile(hZipFile, compressed, dwToRead, &dwTransfered, NULL))
			{
				dwError = GetLastError();
				TRACE_E("Failed to read the ZIP archive, error " << dwError);
				hr = HRESULT_FROM_WIN32(dwError);
				break;
			}

			if (dwTransfered != dwToRead)
			{
				TRACE_E("Read less than expected.");
				hr = HRESULT_FROM_WIN32(ERROR_INVALID_DATA);
				break;
			}

			zctx.avail_in = dwTransfered;
			zctx.next_in = (BYTE *)compressed;

			flush = (dwTransfered < bufferSize) ? SAL_Z_FINISH : 0;
		}

		do
		{
			zctx.avail_out = bufferSize;
			zctx.next_out = (BYTE *)uncompressed;
		
			res = zlib->Inflate(&zctx, flush);
			if (res != SAL_Z_OK && res != SAL_Z_STREAM_END && res != SAL_Z_BUF_ERROR)
			{
				TRACE_E("Inflate() failed with code " << res);
				hr = E_FAIL;
				break;
			}

			dwToWrite = bufferSize - zctx.avail_out;
			if (dwToWrite > 0)
			{
				if (!WriteFile(hDstFile, uncompressed, dwToWrite, &dwTransfered, NULL))
				{
					dwError = GetLastError();
					TRACE_E("Failed to write data to file " << pszDstFileName << ", error " << dwError);
					hr = HRESULT_FROM_WIN32(dwError);
					break;
				}

				crc = SalamanderGeneral->UpdateCrc32(uncompressed, dwToWrite, crc);
			}
		}
		while (res == SAL_Z_BUF_ERROR);

		if (FAILED(hr))
		{
			break;
		}

		dwRemaining -= dwToRead;
		if (res == SAL_Z_STREAM_END)
		{
			assert(dwRemaining == 0);
			break;
		}
	}
	
	res = zlib->InflateEnd(&zctx);
	assert(res == SAL_Z_OK);
	
	CloseHandle(hDstFile);

	if (SUCCEEDED(hr))
	{
		hr = CheckDataDescriptor(hZipFile, fileHeader, &zctx, crc);
	}

	if (FAILED(hr))
	{
		DeleteFile(pszDstFileName);
	}

	free(compressed);
	free(uncompressed);

	return hr;
}


static HRESULT SkipFile(
	__in HANDLE hZipFile,
	__in const PKZIP_FILE_HEADER &fileHeader
)
{
	HRESULT hr;

	SetFilePointer(hZipFile, fileHeader.CompressedSize, NULL, FILE_CURRENT);
	
	hr = CheckDataDescriptor(hZipFile, fileHeader, NULL, 0);
	
	return hr;
}


static HRESULT RestoreFile(
	__in HANDLE hZipFile,
	__in const PKZIP_FILE_HEADER &fileHeader,
	__in_z PCTSTR pszDstFileName
)
{
	HRESULT hr;

	SetFilePointer(hZipFile, fileHeader.CompressedSize, NULL, FILE_CURRENT);
	
	hr = CheckDataDescriptor(hZipFile, fileHeader, NULL, 0);
	
	return hr;
}


HRESULT UnzipArchive(
	__in HANDLE hZipFile,
	__in_z PCSTR pszDestPath
)
{
	DWORD dwRead;
	DWORD dwError;
	PKZIP_FILE_HEADER fileHdr;
	char fileName[MAX_PATH];
	char *s;
	TCHAR szDestFileName[MAX_PATH];
	TCHAR szDestDir[MAX_PATH];
	HRESULT hr = S_OK;
	int cUnpacked = 0;
	OverwriteAction overwrite = OverwriteAsk;

	for (;;)
	{
		if (!ReadFile(hZipFile, &fileHdr, sizeof(fileHdr), &dwRead, NULL))
		{	
			break;
			/*dwError = GetLastError();
			TRACE_E("Failed to read ZIP file header, error " << dwError);
			return HRESULT_FROM_WIN32(dwError);*/
		}

		if (dwRead != sizeof(fileHdr))
		{
			TRACE_E("Bad ZIP file header length.");
			return HRESULT_FROM_WIN32(ERROR_INVALID_DATA);
		}

		if (fileHdr.Signature != ZIP_FILE_SIGNATURE)
		{
			break;
			/*TRACE_E("Bad ZIP file signature.");
			return HRESULT_FROM_WIN32(ERROR_INVALID_DATA);*/
		}

		if (fileHdr.Flags & ZIP_FLAG_ENCRYPTED)
		{
			TRACE_E("Encrypted archives are not supported.");
			return HRESULT_FROM_WIN32(ERROR_UNSUPPORTED_COMPRESSION);
		}

		if (fileHdr.Version > 20)
		{
			TRACE_E("Unsupported ZIP version.");
			return HRESULT_FROM_WIN32(ERROR_UNSUPPORTED_COMPRESSION);
		}

		if (fileHdr.Method != ZIP_METHOD_DEFLATE &&
			fileHdr.Method != ZIP_METHOD_STORE)
		{
			TRACE_E("Unsupported ZIP method.");
			return HRESULT_FROM_WIN32(ERROR_UNSUPPORTED_COMPRESSION);
		}

		if (fileHdr.FileNameLen > sizeof(fileName) - 1)
		{
			TRACE_E("File name in archive too long.");
			return HRESULT_FROM_WIN32(ERROR_INVALID_DATA);
		}

		// read file name in archive
		if (!ReadFile(hZipFile, fileName, fileHdr.FileNameLen, &dwRead, NULL) || dwRead != fileHdr.FileNameLen)
		{
			TRACE_E("Failed to read file name.");
			return HRESULT_FROM_WIN32(ERROR_INVALID_DATA);
		}

		fileName[dwRead] = '\0';
		s = fileName;
		while (*s)
		{
			if (*s == '/')
			{
				*s = '\\';
			}
			++s;
		}

		// skip extra field if present
		if (fileHdr.ExtraLen > 0)
		{
			SetFilePointer(hZipFile, fileHdr.ExtraLen, NULL, FILE_CURRENT);
		}

		StringCchCopy(szDestFileName, COUNTOF(szDestFileName), pszDestPath);
		SalamanderGeneral->SalPathAppend(szDestFileName, fileName, COUNTOF(szDestFileName));
		StringCchCopy(szDestDir, COUNTOF(szDestDir), szDestFileName);
		
		size_t len = _tcslen(szDestDir);
		bool bIsDir = len > 1 && szDestDir[len - 1] == TEXT('\\') && fileHdr.UncompressedSize == 0;
		
		if (!bIsDir)
		{
			s = (TCHAR *)SalamanderGeneral->SalPathFindFileName(szDestDir);
			assert(s != NULL);
			if (s != NULL)
			{
				*s = TEXT('\0');
			}		
		}
#if 0
		DWORD dwAttr = GetFileAttributes(szDestDir);
		if (dwAttr == INVALID_FILE_ATTRIBUTES)
		{
			dwError = SHCreateDirectoryEx(NULL, szDestDir, NULL);
			if (dwError != NO_ERROR)
			{
				TRACE_E("Failed to create destination directory " << szDestDir << ", error " << dwError);
				hr = HRESULT_FROM_WIN32(dwError);
				break;
			}
		}
#else
		dwError; // shut up compiler
		if (!SalamanderGeneral->CheckAndCreateDirectory(szDestDir))
		{
			TRACE_E("Failed to create destination directory " << szDestDir);
			hr = E_FAIL;
			break;
		}
#endif

		bool unpack = true;
		
		if (SalamanderGeneral->FileExists(szDestFileName))
		{
			if (overwrite == OverwriteAsk)
			{
				CFileData file = {0, };
				TCHAR info1[64], info2[64];
				UINT flags;
					
				info1[0] = TEXT('\0');
				if (SUCCEEDED(ReadFileData(NULL, szDestFileName, &file, &flags)))
				{
					FormatFileData(&file, info1, COUNTOF(info1), flags);	
				}

				info2[0] = TEXT('\0');
				if (!(fileHdr.Flags & ZIP_FLAG_DATADESCRIPTOR))
				{
					file.Size.Set(fileHdr.UncompressedSize, 0);
					FormatFileData(&file, info2, COUNTOF(info2), VALID_DATA_SIZE);
				}
				
				int dlgres = SalamanderGeneral->DialogOverwrite(
					SalamanderGeneral->GetMsgBoxParent(),
					BUTTONS_YESALLSKIPCANCEL,
					szDestFileName,
					info1,
					fileName,
					info2);
				if (dlgres == DIALOG_YES) {
					// overwrite this file only
				} else if (dlgres == DIALOG_ALL) {
					// overwrite this file and all others
					overwrite = OverwriteAll;
				} else if (dlgres == DIALOG_SKIP) {
					// skip this file only
					unpack = false;
				} else if (dlgres == DIALOG_SKIPALL) {
					// skip file and all others
					overwrite = OverwriteSkip;
					unpack = false;
				} else if (dlgres == DIALOG_CANCEL) {
					// cancel the operation
					hr = HRESULT_FROM_WIN32(ERROR_CANCELLED);
					break;
				} else {
					assert(0);
				}
			}
			else if (overwrite == OverwriteSkip)
			{
				unpack = false;
			}
			else if (overwrite == OverwriteAll)
			{
				// go ahead and overwrite
			}
		}

		if (unpack && !bIsDir)
		{
			switch (fileHdr.Method)
			{
				case ZIP_METHOD_DEFLATE:			
					hr = InflateFile(hZipFile, fileHdr, szDestFileName);
					break;

				case ZIP_METHOD_STORE:
					hr = RestoreFile(hZipFile, fileHdr, szDestFileName);
					break;

				default:
					assert(0);
			}
		}
		else
		{
			hr = SkipFile(hZipFile, fileHdr);
		}

		if (FAILED(hr))
		{
			break;
		}

		++cUnpacked;
	}

	if (SUCCEEDED(hr) && cUnpacked == 0)
	{
		hr = HRESULT_FROM_WIN32(ERROR_NO_DATA);
	}
	
	return hr;
}
