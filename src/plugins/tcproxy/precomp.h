// stdafx.h : include file for standard system include files,
// or project specific include files that are used frequently, but
// are changed infrequently
//

#pragma once

#define WIN32_LEAN_AND_MEAN
//#define  _WIN32_WINNT 0x0502 
#define WINBASE_DECLARE_RESTORE_LAST_ERROR
#include <winapifamily.h>
#include "salamander.h"
#include <windows.h>
#include <windowsx.h>
#include <shlwapi.h>
#include <shellapi.h>
#include <commctrl.h>
//#include <assert.h>
#include <crtdbg.h>
#define assert		_ASSERTE
#include <tchar.h>

#include "tcsdk\fsplugin.h"
#include "tcsdk\wcxhead.h"
#include "tcsdk\listplug.h"

#define STRSAFE_NO_DEPRECATE
#include <strsafe.h>

#define COUNTOF(a)		(sizeof(a)/sizeof((a)[0]))

#if _MSC_VER < 1600
#define __static_assert_concat(a, b) a##b
#define _static_assert_concat(a, b) __static_assert_concat(a, b)
#define static_assert(e, m) { enum { _static_assert_concat(static_assert_, __COUNTER__) = 1 / (int)(!!(e)) }; }
#endif
