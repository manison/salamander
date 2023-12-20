#include "tcplugdef.inc.h"

#if (TC_UNICODE)
#	define XWIN32_FIND_DATA	WIN32_FIND_DATAW
#else
#	define XWIN32_FIND_DATA	WIN32_FIND_DATAA
#endif

typedef int(__stdcall * XSYM(PFN_FsInit))(
	int /*PluginNr*/,
	XSYM(tProgressProc) /*pProgressProc*/,
	XSYM(tLogProc) /*pLogProc*/,
	XSYM(tRequestProc) /*pRequestProc*/
	);

typedef HANDLE(__stdcall * XSYM(PFN_FsFindFirst))(
	XCHAR* /*Path*/,
	XWIN32_FIND_DATA* /*FindData*/
	);

typedef BOOL(__stdcall * XSYM(PFN_FsFindNext))(
	HANDLE /*Hdl*/,
	XWIN32_FIND_DATA* /*FindData*/
	);

#if (!TC_UNICODE)
typedef int(__stdcall * PFN_FsFindClose)(HANDLE /*Hdl*/);
#endif

typedef BOOL(__stdcall * XSYM(PFN_FsMkDir))(XCHAR* /*Path*/);

typedef int(__stdcall * XSYM(PFN_FsExecuteFile))(
	HWND /*MainWin*/,
	XCHAR* /*RemoteName*/,
	XCHAR* /*Verb*/
	);

typedef int(__stdcall * XSYM(PFN_FsRenMovFile))(
	XCHAR* /*OldName*/,
	XCHAR* /*NewName*/,
	BOOL /*Move*/,
	BOOL /*OverWrite*/,
	RemoteInfoStruct* /*ri*/
	);

typedef int(__stdcall * XSYM(PFN_FsGetFile))(
	XCHAR* /*RemoteName*/,
	XCHAR* /*LocalName*/,
	int /*CopyFlags*/,
	RemoteInfoStruct* /*ri*/
	);

typedef int(__stdcall * XSYM(PFN_FsPutFile))(
	XCHAR* /*LocalName*/,
	XCHAR* /*RemoteName*/,
	int /*CopyFlags*/
	);

typedef BOOL(__stdcall * XSYM(PFN_FsDeleteFile))(XCHAR* /*RemoteName*/);

typedef BOOL(__stdcall * XSYM(PFN_FsRemoveDir))(XCHAR* /*RemoteName*/);

typedef BOOL(__stdcall * XSYM(PFN_FsDisconnect))(XCHAR* /*DisconnectRoot*/);

typedef BOOL(__stdcall * XSYM(PFN_FsSetAttr))(
	XCHAR* /*RemoteName*/,
	int /*NewAttr*/
	);

typedef BOOL(__stdcall * XSYM(PFN_FsSetTime))(
	XCHAR* /*RemoteName*/,
	FILETIME* /*CreationTime*/,
	FILETIME* /*LastAccessTime*/,
	FILETIME* /*LastWriteTime*/
	);

typedef void(__stdcall * XSYM(PFN_FsStatusInfo))(
	XCHAR* /*RemoteDir*/,
	int /*InfoStartEnd*/,
	int /*InfoOperation*/
	);

typedef void(__stdcall * XSYM(PFN_FsGetDefRootName))(
	XCHAR* /*DefRootName*/,
	int /*maxlen*/
	);

typedef int(__stdcall * XSYM(PFN_FsExtractCustomIcon))(
	XCHAR* /*RemoteName*/,
	int /*ExtractFlags*/,
	HICON* /*TheIcon*/
	);

#if (!TC_UNICODE)
typedef void(__stdcall * PFN_FsSetDefaultParams)(
	FsDefaultParamStruct* /*dps*/
	);
#endif

typedef void(__stdcall * XSYM(PFN_FsSetCryptCallback))(
	XSYM(tCryptProc) /*pCryptProc*/,
	int /*CryptoNr*/,
	int /*Flags*/
	);


struct XSYM(TCFSFN)
{
	XFNENTRYW(FsInit)
	XFNENTRYW(FsFindFirst)
	XFNENTRYW(FsFindNext)
	XFNENTRY(FsFindClose)
	XFNENTRYW(FsMkDir)
	XFNENTRYW(FsExecuteFile)
	XFNENTRYW(FsRenMovFile)
	XFNENTRYW(FsGetFile)
	XFNENTRYW(FsPutFile)
	XFNENTRYW(FsDeleteFile)
	XFNENTRYW(FsRemoveDir)
	XFNENTRYW(FsDisconnect)
	XFNENTRYW(FsSetAttr)
	XFNENTRYW(FsSetTime)
	XFNENTRYW(FsStatusInfo)
	XFNENTRYW(FsGetDefRootName)
	XFNENTRYW(FsExtractCustomIcon)
	XFNENTRY(FsSetDefaultParams)
	XFNENTRYW(FsSetCryptCallback)
};

#undef XWIN32_FIND_DATA
#include "tcplugdef.pop.h"
