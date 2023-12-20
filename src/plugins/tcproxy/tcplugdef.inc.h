
#define XFNENTRY(sym)		PFN_##sym	sym;
#if (TC_UNICODE)
#	define XCHAR		WCHAR
#	define XSYM(sym)	sym##W
#	define XFNENTRYW(sym)	PFN_##sym##W	sym##W;
#else
#	define XCHAR		CHAR
#	define XSYM(sym)	sym
#	define XFNENTRYW(sym)	XFNENTRY(sym)
#endif
