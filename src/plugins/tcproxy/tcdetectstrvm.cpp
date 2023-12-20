// tcdetectstrvm.cpp : Defines the entry point for the console application.
//

#include "precomp.h"
#include "detectstrvm.h"
#include "tcdetectstrvm.h"


#define	TEST0	0
#define TEST1	0
#define TEST2	0
#define TEST3	0
#define TEST	(TEST0 || TEST1 || TEST2)


using namespace DetectString;


const DetectFunctionTable::FUNCTION DetectFunctionTable::s_fns[] = {
	{ _T("[]"),		},
	{ _T("EXT"),		},
	{ _T("SIZE"),		},
	{ _T("FIND"),		},
	{ _T("FINDI"),		},
	{ _T("FORCE"),		},
	{ _T("MULTIMEDIA"),	},
};


int DetectFunctionTable::LookupFunction(const FunctionNode &fn)
{
	const _TCHAR *name = fn.GetName();
	
	for (int i = 0; i < _countof(s_fns); i++)
	{
		if (_tcsicmp(s_fns[i].name, name) == 0)
		{
			return i;
		}
	}

	return FnUnknown;
}

int DetectFunctionTable::Call(int iFunction, DetectString::Stack &stack)
{
	switch (iFunction)
	{
		case FnArrayOperator:			
		{
			StackSlot slot;
			if (stack.Pop(slot) && slot.type == SlotNumber)
			{				
				unsigned b;
				if (GetFileContent(slot.n, b))
				{
					stack.PushNumber(b);
					return 0;
				}
				else
				{
					// The index may be out of file-size
					// or there is and access failure.
					// Push a huge number so comparison
					// is likely to fail.
					stack.PushNumber(-2); // 0xFFFFFFFE
					return 0;
				}
			}
			break;
		}
		
		case FnExt:
		{
			stack.PushString(GetFileExtension());
			return 0;
		}

		case FnSize:
		{
			stack.PushNumber(GetFileSize());
			return 0;
		}

		case FnFind:
		case FnFindi:
		{
			StackSlot slot;
			if (stack.Pop(slot) && slot.type == SlotString)
			{
				stack.PushNumber(SearchFileContent(slot.s, iFunction == FnFind));
				return 0;
			}
			break;
		}

		case FnForce:
		case FnMultimedia:
		{
			stack.PushNumber(1);
			return 0;
		}
	}

	return -1;
}


const _TCHAR * DetectFunctionTable::GetFileExtension()
{
	if (m_pszExt)
		return m_pszExt;
	
	_ASSERTE(m_pszFileName);

	m_pszExt = _tcsrchr(m_pszFileName, _T('.'));
	if (m_pszExt != NULL)
	{
		++m_pszExt;
	}
	else
	{
		m_pszExt = _T("");
	}
	
	return m_pszExt;
}


int DetectFunctionTable::GetFileSize()
{
	if (m_bCachedFileSize)
		return m_nFileSize;

	_ASSERTE(m_pszFileName);
	
	WIN32_FIND_DATA wfd; 
	HANDLE hFind = FindFirstFile(m_pszFileName, &wfd);
	if (hFind != INVALID_HANDLE_VALUE)
	{
		if (wfd.nFileSizeHigh != 0)
		{
			m_nFileSize = INT_MAX;
		}
		else if (wfd.nFileSizeLow > INT_MAX)
		{
			m_nFileSize = INT_MAX;
		}
		else
		{
			m_nFileSize = wfd.nFileSizeLow;
		}

		FindClose(hFind);
		m_bCachedFileSize = true;
	}

	return m_nFileSize;
}


bool DetectFunctionTable::GetFileContent(size_t i, unsigned &b)
{
	unsigned char *pContent = (unsigned char *)GetContent();
	if (i < m_cbContent)
	{
		__try
		{
			b = pContent[i];
			return true;
		}
		__except(EXCEPTION_CONTINUE_EXECUTION)
		{
		}
	}

	return false;
}


const char * DetectFunctionTable::DetectStrStr(const char *big, const char *little, size_t max)
{
	size_t ll;

	if( ((const char *)0 == big) || ((const char *)0 == little) ) return (char *)0;
	if( ((char)0 == *big) || ((char)0 == *little) ) return (char *)0;

	ll = strlen(little);
	if( ll > (size_t)max ) return (char *)0;
	max -= ll;
	max++;

	for( ; max && *big; big++, max-- )
		if( *little == *big )
			if( 0 == strncmp(big, little, ll) )
				return (char *)big;

	return (char *)0;
}


const char * DetectFunctionTable::DetectStrStrI(const char *big, const char *little, size_t max)
{
	size_t ll;

	if( ((const char *)0 == big) || ((const char *)0 == little) ) return (char *)0;
	if( ((char)0 == *big) || ((char)0 == *little) ) return (char *)0;

	ll = strlen(little);
	if( ll > (size_t)max ) return (char *)0;
	max -= ll;
	max++;

	for( ; max && *big; big++, max-- )
		if( tolower(*little) == tolower(*big) )
			if( 0 == _strnicmp(big, little, ll) )
				return (char *)big;

	return (char *)0;
}


int DetectFunctionTable::SearchFileContent(const _TCHAR *s, bool bCaseSensitive)
{
	char *pContent = (char *)GetContent();
	if (m_cbContent > 0)
	{
		__try
		{
			if (bCaseSensitive)
			{
				return DetectStrStr(pContent, s, m_cbContent) != NULL;
			}
			else
			{
				return DetectStrStrI(pContent, s, m_cbContent) != NULL;
			}
		}
		__except(EXCEPTION_CONTINUE_EXECUTION)
		{
		}
	}

	return 0;
}


bool DetectFunctionTable::Open(const _TCHAR *pszFileName)
{
	_ASSERTE(m_pszFileName == NULL);

	size_t len = _tcslen(pszFileName);
	m_pszFileName = new _TCHAR[len + 1];
	_tcscpy_s(m_pszFileName, len + 1, pszFileName);

	return true;
}


void DetectFunctionTable::Close()
{
	if (m_pContent)
	{
		UnmapViewOfFile(m_pContent);
		m_pContent = NULL;
		m_cbContent = 0;
	}

	delete [] m_pszFileName;
	m_pszFileName = NULL;

	m_pszExt = NULL;

	m_bCachedFileSize = false;
	m_nFileSize = 0;
}


const void * DetectFunctionTable::GetContent()
{
	if (m_pContent != NULL)
		return m_pContent;
	
	int nSize = GetFileSize();
	if (nSize > 0)
	{
		HANDLE hFile = CreateFile(
			m_pszFileName,
			GENERIC_READ,
			FILE_SHARE_READ|FILE_SHARE_WRITE|FILE_SHARE_DELETE,
			NULL,
			OPEN_EXISTING,
			0,
			NULL);
		if (hFile != INVALID_HANDLE_VALUE)
		{
			if (nSize > 8192)
			{
				nSize = 8192;
			}
			
			HANDLE hMapping = CreateFileMapping(
				hFile,
				NULL,
				PAGE_READONLY,
				0,
				nSize,
				NULL);
			if (hMapping)
			{
				m_pContent = MapViewOfFile(hMapping, FILE_MAP_READ, 0, 0, nSize);
				if (m_pContent != NULL)
				{
					m_cbContent = nSize;
				}
				CloseHandle(hMapping);
			}

			CloseHandle(hFile);
		}
	}

	return m_pContent;
}

void DetectFunctionTable::ExtractExtensions(
	__in_z PCTSTR pszDetectString,
	__out_ecount_z(cchExtMax) PTSTR pszExts,
	__in size_t cchExtMax,
	__in bool bWildcards
)
{
	Lexan l(pszDetectString);
	Token t;
	enum 
	{
		ExpectExt,
		ExpectEq,
		ExpectStr
	} state = ExpectExt;
	const TCHAR *EXTFN_NAME = s_fns[FnExt].name;
	size_t EXTFN_LEN = _tcslen(EXTFN_NAME);

	while (l.NextToken(t), t.type != TokenTerminate && t.type != TokenError)
	{
		switch (state)
		{
			case ExpectExt:
				if (t.type == TokenIdent &&
					t.string.len == EXTFN_LEN &&
					_tcsnicmp(t.string.s, EXTFN_NAME, EXTFN_LEN) == 0)
				{
					state = ExpectEq;
				}
				else
				{
					// stay in expectation state
				}
				break;

			case ExpectEq:
				if (t.type == TokenEq)
				{
					state = ExpectStr;
				}
				else
				{
					state = ExpectExt;
				}
				break;

			case ExpectStr:
				if (t.type == TokenString)
				{
					if (pszExts[0] != _T('\0'))
					{
						StringCchCat(pszExts, cchExtMax, _T(";"));
					}
					
					if (bWildcards)
					{
						StringCchCat(pszExts, cchExtMax, _T("*."));
					}

					StringCchCatN(pszExts, cchExtMax, 
						t.string.s, t.string.len);
				}
				
				// return to expectation state and expect
				// another extension
				state = ExpectExt;
				break;

			default:
				state = ExpectExt;
		}
	}
}


static void DumpByteCode(const ByteCode &b)
{
	size_t len = b.GetLength();

	for (size_t i = 0; i < len; i++)
	{
		switch (b[i])
		{
			case OpNoop:
				_tprintf(_T("NOP\n"));
				break;
		
			case OpPushNum:
				_tprintf(_T("PUSH NUM %d\n"), b[++i]);
				break;

			case OpEq:
				_tprintf(_T("EQ\n"));
				break;

			case OpNotEq:
				_tprintf(_T("NOT EQ\n"));
				break;

			case OpLt:
				_tprintf(_T("LT\n"));
				break;

			case OpGt:
				_tprintf(_T("GT\n"));
				break;

			case OpAnd:
				_tprintf(_T("AND\n"));
				break;

			case OpOr:
				_tprintf(_T("OR\n"));
				break;

			case OpNeg:
				_tprintf(_T("NEG\n"));
				break;

			case OpPushString:
			{
				size_t size = b[i+1];
				_tprintf(_T("PUSH STR [%u] '%s'\n"), size, b.Gets(i+2));
				i += size;
				break;
			}

			case OpCallFunc:
				_tprintf(_T("CALL %u\n"), b[++i]);

				break;

			default:
				_tprintf(_T("??? <%02X>\n"), b[i]);
		}
	}
}


#if TEST0 || TEST1
static const _TCHAR * STRINGS[] = {
	_T("EXT=\"WAV\" | EXT=\"AVI\""),
	_T("EXT=\"TXT\" & !(FINDI(\"<HEAD>\") | FINDI(\"<BODY>\"))"),
	_T("EXT=\"WAV\" & [0]=\"R\" & [1]=\"I\" & [2]=\"F\" & [3]=\"F\" & FIND(\"WAVEfmt\")"),
	_T("EXT=\"WAV\" & (SIZE<1000000 | FORCE)"),
	_T("([0]=\"P\" & [1]=\"K\" & [2]=3 & [3]=4) | ([0]=\"P\" & [1]=\"K\" & [2]=7 & [3]=8)"),
	_T("find (\"ho\") & [5]=\"k\""),
	_T("exprA=\"a\" & exprB | exprC<5 & exprD!=b "),
	_T("(EXT=\"wav\")"),
	_T("6=7 | 1 < 2 & EXT=\"goo\""),
	_T("66 = \"A\""),
	_T("\"foo\" != \"goo\""),
	_T("!(1)"),
};

#define TEST_STR	9

#endif

#if TEST0

static const _TCHAR * TOKEN_NAMES[] = {
	_T("Invalid"),	// invalid _T("
	_T("Ident"),	// some identifier
	_T("String"),	// "string"
	_T("Number"),	// number
	_T("Deref"),	// array operator [NN]
	_T("Eq"),	// equal =
	_T("NotEq"),	// not equal !=
	_T("Lt"),	// less than <
	_T("Gt"),	// greater than >
	_T("Neg"),	// negate !
	_T("And"),	// logical and &
	_T("Or"),	// logical or |
	_T("LeftPar"),	// left parenthesis (
	_T("RightPar"),	// right parenthesis )
	_T("Error"),	// error occured
	_T("Terminate"),// end of parsing
};


void PrintToken(const Token &t)
{
	_tprintf(_T("%s"), TOKEN_NAMES[t.type]);
	
	if (t.type == TokenString || t.type == TokenIdent)
	{
		_tprintf(_T("\t[%u]\t'%.*s'"), t.string.len, t.string.len, t.string.s);
	}
	else if (t.type == TokenNumber || t.type == TokenDeref)
	{
		_tprintf(_T("\t%d"), t.number.n);
	}
	else if (t.type == TokenError)
	{
		switch (t.error.code)
		{
			case LexOk:
				_tprintf(_T("\tOK"));
				break;
			case LexCharExpected:
				_tprintf(_T("\t'%c' expected"), t.error.ch);
				break;
			case LexUnexpected:
				_tprintf(_T("\tunexpected characted '%c'"), t.error.ch);
				break;
			case LexNumberExpected:
				_tprintf(_T("\tnumber expected"));
				break;
			default:
				_tprintf(_T("\t??? (%d)"), t.error.code);
		}
	}

	_tprintf(_T("\n"));
}

void Test0()
{
	Lexan l;

	l.Initialize(STRINGS[TEST_STR]);

	Token t;
	l.NextToken(t);

	while (t.type != TokenError && t.type != TokenTerminate)
	{
		PrintToken(t);
		l.NextToken(t);
	}

	PrintToken(t);
}
#endif


#if TEST1
void Test1()
{
	Lexan l(STRINGS[TEST_STR]);
	FrontEnd f;
	VirtualMachine vm;
	DetectFunctionTable fnt;
	ByteCode b;
	
	f.SetFunctionLookupTable(&fnt);
	vm.SetFunctionTable(&fnt);

	if (f.Parse(l))
	{
		f.Dump();

		if (f.Compile(b))
		{
			size_t len = b.GetLength();
			_tprintf(_T("Bytecode length: %u\n"), len);
			DumpByteCode(b);

			if (vm.Execute(b))
			{
				StackSlot slot;
				if (vm.GetResult(slot))
				{
					if (slot.type == SlotNumber)
					{
						_tprintf(_T("Result: %d\n"), slot.n);
					}
					else if (slot.type == SlotString)
					{
						_tprintf(_T("Result: '%s'\n"), slot.s);
					}
					else
					{
						_tprintf(_T("Unknown result\n"));
					}
				}
				else
				{
					_tprintf(_T("Failed to obtain the result\n"));
				}
			}
			else
			{
				_tprintf(_T("Failed to execute the bytecode\n"));
			}
		}
		else
		{
			_tprintf(_T("Error during compile pass\n"));
		}
	}
	else
	{
		_tprintf(_T("Parse error: %s\n"), f.GetErrorDescription());
	}
}
#endif


#if TEST2 || TEST3

void SetAttr(WORD clr)
{
	SetConsoleTextAttribute(GetStdHandle(STD_OUTPUT_HANDLE), clr);
}

#define ATTR_WHITE	(FOREGROUND_RED | FOREGROUND_GREEN | FOREGROUND_BLUE)
#define ATTR_HIWHITE	(ATTR_WHITE | FOREGROUND_INTENSITY)
#define ATTR_RED	(FOREGROUND_RED | FOREGROUND_INTENSITY)
#define ATTR_YELLOW	(FOREGROUND_RED | FOREGROUND_GREEN | FOREGROUND_INTENSITY)
#define ATTR_BLUE	(FOREGROUND_BLUE | FOREGROUND_INTENSITY)
#define ATTR_GREEN	(FOREGROUND_GREEN | FOREGROUND_INTENSITY)
#define ATTR_NORMAL	ATTR_WHITE

#endif

#if TEST2

unsigned g_totalByteCodeLen;
unsigned g_stringsCompiled;
unsigned g_totalMaxStackDepth;


void TestDetectString(const _TCHAR *szDetect)
{
	Lexan l(szDetect);
	FrontEnd f(l);
	ByteCode b;
	DetectFunctionTable fn;
	VirtualMachine vm;

	f.SetFunctionLookupTable(&fn);
	vm.SetFunctionTable(&fn);

	//fn.Open(_T("E:\\projects\\tcdetectstrvm\\detectstrvm.cpp"));
	//fn.Open(_T("E:\\salamander\\tcproxy\\tcplugins\\wlx\\wlxflic.zip"));
	//fn.Open(_T("E:\\salamander\\tcproxy\\tcplugins\\wlx\\wlxflic.zip"));	
	fn.Open(_T("D:\\test.html"));

	if (f.Parse())
	{
		if (f.Compile(b))
		{
			SetAttr(ATTR_GREEN);
			_tprintf(_T("bytecode length: %u\n"), b.GetLength());
			SetAttr(ATTR_NORMAL);

			if (b.GetLength() > 0)
			{
				g_totalByteCodeLen += b.GetLength();
				++g_stringsCompiled;

				if (vm.Execute(b))
				{
					SetAttr(ATTR_BLUE);
					_tprintf(("max stack depth: %u\n"), vm.GetStackMaxDepth());
					SetAttr(ATTR_NORMAL);

					StackSlot s;
					if (vm.GetResult(s))
					{
						if (s.type == SlotNumber)
						{
							SetAttr(ATTR_GREEN);
							_tprintf(_T("result: %d\n"), s.n);
							SetAttr(ATTR_NORMAL);
						}
						else
						{
							SetAttr(ATTR_RED);
							_tprintf(_T("unknown result type\n"));
							SetAttr(ATTR_NORMAL);
						}
					}
					else
					{
						SetAttr(ATTR_RED);
						_tprintf(_T("failed to get result\n"));
						SetAttr(ATTR_NORMAL);	
					}
				}
				else
				{
					SetAttr(ATTR_RED);
					_tprintf(_T("execution failed\n"));
					SetAttr(ATTR_NORMAL);	
				}
			}
		}
		else
		{
			SetAttr(ATTR_RED);
			_tprintf(_T("failed to compile\n"));
			SetAttr(ATTR_NORMAL);
		}
	}
	else
	{
		SetAttr(ATTR_RED);
		_tprintf(_T("failed to parse\n"));
		SetAttr(ATTR_NORMAL);
	}
}

#endif


#if TEST3

void SearchExtensions(const _TCHAR *szDetect)
{
	TCHAR szExtensions[1024] = {0, };

	DetectFunctionTable::ExtractExtensions(szDetect, szExtensions, 1024, true);

	SetAttr(ATTR_GREEN);
	_tprintf(_T("extensions: %s\n"), szExtensions);
	SetAttr(ATTR_NORMAL);
}

#endif


#if TEST2 || TEST3

void TestWcl(const _TCHAR *pszFileName)
{
	SetAttr(ATTR_HIWHITE);
	_tprintf(_T("%s: "), pszFileName);
	HMODULE hMod = LoadLibrary(pszFileName);
	if (hMod == NULL)
	{
		SetAttr(ATTR_YELLOW);
		_tprintf(_T("failed to load (%u)\n\n"), GetLastError());
		SetAttr(ATTR_NORMAL);
		return;
	}
	
	void (__stdcall * GetDetectString)(char *, int) = (void (__stdcall *)(char *, int))GetProcAddress(hMod, "ListGetDetectString");
	if (GetDetectString == NULL)
	{
		SetAttr(ATTR_YELLOW);
		_tprintf(_T("detect string n/a\n\n"));
		SetAttr(ATTR_NORMAL);
		FreeLibrary(hMod);
		return;
	}
	
	char szDetect[2048] = {0 ,};

	GetDetectString(szDetect, 2048);
	
	SetAttr(ATTR_WHITE);
	_tprintf(_T("%hs\n"), szDetect);
	SetAttr(ATTR_NORMAL);
	
	FreeLibrary(hMod);

#if TEST2 
	TestDetectString(szDetect);
#endif

#if TEST3
	SearchExtensions(szDetect);
#endif

	SetAttr(ATTR_NORMAL);
	_tprintf(_T("\n"));
}

void Test23()
{
	WIN32_FIND_DATA wfd;
	HANDLE hFind = FindFirstFile(_T("*.wlx"), &wfd);
	bool ok = (hFind != INVALID_HANDLE_VALUE);
	while (ok)
	{
		TestWcl(wfd.cFileName);
		ok = FindNextFile(hFind, &wfd) != FALSE;
	}

	if (hFind != INVALID_HANDLE_VALUE)
	{
		FindClose(hFind);
	}

#if TEST2
	SetAttr(ATTR_BLUE);
	_tprintf(_T("Total bytecode length: %u\n"), g_totalByteCodeLen);
	_tprintf(_T("Strings successfuly compiled: %u\n"), g_stringsCompiled);
	_tprintf(_T("Average bytecode length: %.1f\n"), (double)g_totalByteCodeLen / g_stringsCompiled);
	SetAttr(ATTR_NORMAL);
#endif
}
#endif


#if TEST

int _tmain(int argc, _TCHAR* argv[])
{		
	_CrtSetDbgFlag( _CRTDBG_LEAK_CHECK_DF | _CrtSetDbgFlag(_CRTDBG_REPORT_FLAG) );

#if TEST0
	Test0();
#endif 

#if TEST1
	Test1();
#endif

#if TEST2 || TEST3
	Test23();
	//TestDetectString(_T("FIND(\"<BODY>\")"));
#endif

	return 0;
}

#endif
