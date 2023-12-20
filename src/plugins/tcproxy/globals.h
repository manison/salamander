#pragma once

/// General services
extern CSalamanderGeneralAbstract *SalamanderGeneral;

/// Debug services, needed by "dbg.h"
extern CSalamanderDebugAbstract *SalamanderDebug;

/// GUI services
extern CSalamanderGUIAbstract *SalamanderGUI;

/// Plugin interface version.
extern int SalamanderVersion;


#ifdef _SALPLUG_H
/// basic plugin interface for Salamander
extern CPluginInterface PluginInterface;

/// file-system interface for Salamander
extern CPluginInterfaceForFS InterfaceForFS;

/// archiver interface for Salamander
extern CPluginInterfaceForArchiver InterfaceForArchiver;

/// viewer interface for Salamander
extern CPluginInterfaceForViewer InterfaceForViewer;
#endif


/// name of the filesystem assigned to us by Salamander
/// (need not to be the same as suggested name) 
extern TCHAR g_szAssignedFSName[MAX_PATH];
extern int g_cchAssignedFSName;


#ifdef _TCFS_H
/// interface of the TC FS plugin
extern CTcFsPlugin g_oTcFsPlugin;
#endif

#ifdef _TCPACK_H
/// interface of the TC packer plugin
extern CTcPackPlugin g_oTcPackPlugin;
#endif

#ifdef _TCLIST_H
/// Interface of the TC lister plugin
extern CTcListPlugin g_oTcListPlugin;
#endif

#ifdef _SHIM_H
/// Shim manager instance
extern CShimManager g_oShimMgr;
#endif


// module handle
extern HINSTANCE g_hInstance;


// handle to the image list containing simple file icons
extern HIMAGELIST g_himlSimpleIcons;


// global Salamander variables shared between FS and archiver
extern const CFileData **g_transferFileData;
extern int              *g_transferIsDir;
extern char             *g_transferBuffer;
extern int              *g_transferLen;
extern DWORD            *g_transferRowData;
extern CPluginDataInterfaceAbstract **g_transferPluginDataIface;
extern DWORD            *g_transferActCustomData;


/// Returns title string for message boxes.
static inline LPCTSTR GetMsgBoxCaption()
{
	return TEXT("Total Commander Proxy");
}


static inline LPCTSTR GetPluginName()
{
	return GetMsgBoxCaption();
}


HINSTANCE GetLangInstance(); // we need external linkage

/// Sets language resource instance.
static inline void SetLangInstance(HINSTANCE hinstLang)
{
	extern HINSTANCE g_hLangInst;
	g_hLangInst = hinstLang;
}


enum SIMPLE_ICON {
	IMGI_SIMPLE_DIR,
	IMGI_SIMPLE_FILE
};


/// Handle to manual event to lock all the plugin's files in the cache.
extern HANDLE g_hCacheLock;


enum INSTALL_EXTENSION
{
	INSTEXT_NONE,
	INSTEXT_VIEWER,
	INSTEXT_ARCHIVER,
};

#define INSTEXT_LEN	256
extern INSTALL_EXTENSION g_installExtenstionType;
extern TCHAR g_szInstallExtensions[INSTEXT_LEN];
