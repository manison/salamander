#ifndef _TCLIST_H
#define _TCLIST_H

#pragma once

#include "tcplugin.h"
#include "fence.h"


#define MAKE_TCLIST_HRESULT(e)	MAKE_HRESULT(SEVERITY_ERROR, 0x2004, e)



typedef HWND (__stdcall * PFN_ListLoad)(HWND ParentWin,char* FileToLoad,int ShowFlags);
typedef int (__stdcall * PFN_ListLoadNext)(HWND ParentWin,HWND PluginWin,char* FileToLoad,int ShowFlags);
typedef void (__stdcall * PFN_ListCloseWindow)(HWND ListWin);
typedef void (__stdcall * PFN_ListGetDetectString)(char* DetectString,int maxlen);
typedef int (__stdcall * PFN_ListSearchText)(HWND ListWin,char* SearchString,int SearchParameter);
typedef int (__stdcall * PFN_ListSearchDialog)(HWND ListWin,int FindNext);
typedef int (__stdcall * PFN_ListSendCommand)(HWND ListWin,int Command,int Parameter);
typedef int (__stdcall * PFN_ListPrint)(HWND ListWin,char* FileToPrint,char* DefPrinter,
                        int PrintFlags,RECT* Margins);
typedef int (__stdcall * PFN_ListNotificationReceived)(HWND ListWin,int Message,WPARAM wParam,LPARAM lParam);
typedef void (__stdcall * PFN_ListSetDefaultParams)(ListDefaultParamStruct* dps);
typedef HBITMAP (__stdcall * PFN_ListGetPreviewBitmap)(char* FileToLoad,int width,int height,
    char* contentbuf,int contentbuflen);

struct TCLISTFN {
	// mandatory
	__PFN_ENTRY(ListLoad)

	// optional
	__PFN_ENTRY(ListLoadNext)
	__PFN_ENTRY(ListCloseWindow)
	__PFN_ENTRY(ListGetDetectString)
	__PFN_ENTRY(ListSearchText)
	__PFN_ENTRY(ListSearchDialog)
	__PFN_ENTRY(ListSendCommand)
	__PFN_ENTRY(ListPrint)
	__PFN_ENTRY(ListNotificationReceived)
	__PFN_ENTRY(ListSetDefaultParams)
	__PFN_ENTRY(ListGetPreviewBitmap)
};

typedef TCLISTFN TCLISTFNW; // TODO


/// Total Commander lister plugin proxy.
class CTcListPlugin : public TTcPlugin<CTcListPlugin, TCLISTFN, TCLISTFNW>
{
protected:
	typedef TTcPlugin<CTcListPlugin, TCLISTFN, TCLISTFNW> _baseClass;

	int TcListExceptionHandler(DWORD uExceptionCode)
	{
		return TcDefExceptionHandler(uExceptionCode);
	}

private:
	HWND ListLoadProtected(
		__in HWND hwndParent,
		__in LPCTSTR pszFileName,
		__in UINT uFlags
	);
	
public:
	/// Contructor.
	CTcListPlugin();

	/// Destructor.
	~CTcListPlugin();

	/// \brief Loads the plugin DLL.
	/// \param pszFileName File name of the DLL.
	/// \return If succeeds, return S_OK, otherwise E_xxx code.
	HRESULT Load(LPCTSTR pszFileName);

	/// \brief Unloads the DLL.
	HRESULT Unload();

	/// \brief Initializes the plugin.
	HRESULT Initialize();

	HRESULT CreateLister(
		__out HWND *phwndLister,
		__in HWND hwndParent,
		__in LPCTSTR pszFileName,
		__in UINT uFlags);
	HRESULT DestroyLister(__in HWND hwndLister);
	HRESULT SetDefaultParams(__in ListDefaultParamStruct *dps);
	HRESULT SetDefaultParams();

	bool HasDetectStringCapability()
	{
		return m_dll.fn.ListGetDetectString != NULL;
	}

	HRESULT GetDetectString(
		__out_ecount(nMaxLen) LPTSTR pszDetectString,
		__in int nMaxLen);

	HRESULT SendCommand(
		__in HWND hwndLister,
		__in int nCommand,
		__in int nParam);

	HRESULT NotificationReceived(
		__in HWND hwndLister,
		__in UINT uMsg,
		__in WPARAM wParam,
		__in LPARAM lParam,
		__out LRESULT &lResult);
};

#endif // _TCPACK_H
