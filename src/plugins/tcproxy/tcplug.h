#pragma once


// see another TC_E_xxx definitions in tcfs.h and tcpack.h
#define TC_E_EXCEPTION		MAKE_HRESULT(SEVERITY_ERROR, 0x2001, 10)
#define TC_E_SILENT		MAKE_HRESULT(SEVERITY_ERROR, 0x2001, 11)



HRESULT InitializeTcPlug();
HRESULT UninitializeTcPlug();
