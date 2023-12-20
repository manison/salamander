#include "precomp.h"
#include "resource.h"
#include "tcfs.h"
#include "tcpack.h"
#include "tclist.h"
#include "salplug.h"
#include "shim.h"
#include "globals.h"


// general services
CSalamanderGeneralAbstract *SalamanderGeneral;

// debug services, needed by "dbg.h"
CSalamanderDebugAbstract *SalamanderDebug;

// GUI services
CSalamanderGUIAbstract *SalamanderGUI;

/// Plugin interface version.
int SalamanderVersion;

/// SalamanderConnect interface, valid thru SalamanderPluginEntry only 
CSalamanderConnectAbstract *SalamanderConnect;


// basic plugin interface for Salamander
CPluginInterface PluginInterface;

// file-system interface for Salamander
CPluginInterfaceForFS InterfaceForFS;

// archiver interface for Salamander
CPluginInterfaceForArchiver InterfaceForArchiver;

// viewer interface for Salamander
CPluginInterfaceForViewer InterfaceForViewer;


// name of the filesystem assigned to us by Salamander
// (need not to be the same as suggested name) 
TCHAR g_szAssignedFSName[MAX_PATH];
int g_cchAssignedFSName;


/// Interface of the TC plugin.
CTcFsPlugin g_oTcFsPlugin;

/// Interface of the TC packer plugin.
CTcPackPlugin g_oTcPackPlugin;

/// Interface of the TC lister plugin.
CTcListPlugin g_oTcListPlugin;

/// Shim manager instance.
CShimManager g_oShimMgr;


/// Module handle.
HINSTANCE g_hInstance;

/// Language resource instance.
HINSTANCE g_hLangInst;

HINSTANCE GetLangInstance()
{
	return g_hLangInst;
}


/// Global Salamander variables shared between FS and archiver.
const CFileData **g_transferFileData;
int              *g_transferIsDir;
char             *g_transferBuffer;
int              *g_transferLen;
DWORD            *g_transferRowData;
CPluginDataInterfaceAbstract **g_transferPluginDataIface;
DWORD            *g_transferActCustomData;


/// Handle to manual event to lock all the plugin's files in the cache.
HANDLE g_hCacheLock;


INSTALL_EXTENSION g_installExtenstionType;
TCHAR g_szInstallExtensions[INSTEXT_LEN];
