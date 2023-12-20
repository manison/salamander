#include "precomp.h"
#include "detectstrvm.h"
#include <crtdbg.h>


using namespace DetectString;


#ifdef DUMP_VM_TREE
void DetectString::Indent(int nLevel)
{
	for (int i = 0; i < nLevel; i++)
	{
		_tprintf(_T("--"));
	}
}
#endif


////////////////////////////////////////////////////////////////////////////////


void Lexan::NextToken(Token &t)
{
	memset(&t, 0, sizeof(Token));

	while (_istspace(*m_p))
	{
		++m_p;
	}

	if (*m_p == _T('\0'))
	{
		t.type = TokenTerminate;
	}
	else if (_istdigit(*m_p))
	{
		t.type = TokenNumber;
		t.number.n = 0;
		do
		{
			t.number.n *= 10;
			t.number.n += *m_p - _T('0');
			++m_p;
		} while (_istdigit(*m_p));

	}
	else if (_istalpha(*m_p))
	{
		t.type = TokenIdent;
		t.string.s = m_p;
		t.string.len = 0;
		do
		{
			++m_p;
		}
		while (_istalpha(*m_p));
		t.string.len = m_p - t.string.s;
	}
	else
	{
		switch (*m_p)
		{
			case _T('"'):
				t.type = TokenString;
				++m_p;
				t.string.s = m_p;
				t.string.len = 0;
				while (*m_p != _T('"') && *m_p != _T('\0'))
				{
					++m_p;
				}
				if (*m_p == _T('"'))
				{
					t.string.len = m_p - t.string.s;
					++m_p;
				}
				else
				{
					t.type = TokenError;
					t.error.code = LexCharExpected;
					t.error.ch = _T('"');
				}
				break;

			case _T('='):
				t.type = TokenEq;
				++m_p;
				break;

			case _T('|'):
				t.type = TokenOr;
				++m_p;
				break;

			case _T('&'):
				t.type = TokenAnd;
				++m_p;
				break;

			case _T('<'):
				t.type = TokenLt;
				++m_p;
				break;

			case _T('>'):
				t.type = TokenGt;
				++m_p;
				break;

			case _T('('):
				t.type = TokenLeftPar;
				++m_p;
				break;

			case _T(')'):
				t.type = TokenRightPar;
				++m_p;
				break;
			
			case _T('['):
				++m_p;
				if (_istdigit(*m_p))
				{
					t.type = TokenDeref;
					t.number.n = 0;
					do
					{
						t.number.n *= 10;
						t.number.n += *m_p - _T('0');
						++m_p;	
					} while (_istdigit(*m_p));

					if (*m_p == _T(']'))
					{
						++m_p;
					}
					else
					{
						t.type = TokenError;
						t.error.code = LexCharExpected;
						t.error.ch = _T(']');
					}
				}
				else
				{
					t.type = TokenError;
					t.error.code = LexNumberExpected;
				}
				break;

			case _T('!'):
				++m_p;
				if (*m_p == _T('='))
				{
					t.type = TokenNotEq;
					++m_p;
				}
				else
				{
					t.type = TokenNeg;
				}
				break;

			default:
				t.type = TokenError;
				t.error.code = LexUnexpected;
				t.error.ch = *m_p;
		}
	}
}


////////////////////////////////////////////////////////////////////////////////


bool FrontEnd::Parse()
{	
	delete m_pRoot;
	m_pRoot = NULL;

	if (NextToken())
	{
		m_pRoot = ParseStatement();
	}
	
	if (m_token.type != TokenTerminate)
	{
		return false;
	}
	
	return true;
}


TreeNode * FrontEnd::ParseOperand()
{
	TreeNode *pNode;	

	switch (m_token.type)
	{
		case TokenNumber:
			pNode = new NumberNode(m_token.number.n);
			if (!NextToken())
				return NULL;
			return pNode;

		case TokenString:
			pNode = new StringNode(m_token.string.s, m_token.string.len); 
			if (!NextToken())
				return NULL;
			return pNode;

		case TokenIdent:
		{
			FunctionNode *pFunc;
			pFunc = new FunctionNode(new StringNode(m_token.string.s, m_token.string.len));
			if (!NextToken())
			{
				delete pFunc;
				return NULL;
			}

			if (m_token.type == TokenLeftPar)
			{
				if (!NextToken())
				{
					delete pFunc;
					return NULL;
				}
				if (m_token.type == TokenString)
				{
					pFunc->AddParam(new StringNode(m_token.string.s, m_token.string.len));
					if (!NextToken())
					{
						delete pFunc;
						return NULL;
					}
					if (m_token.type != TokenRightPar)
					{
						delete pFunc;
						pFunc = NULL;
					}

					if (!NextToken())
					{
						delete pFunc;
						return NULL;
					}
				}
				else
				{
					delete pFunc;
					pFunc = NULL;
				}
			}
			return pFunc;
		}

		case TokenDeref:
		{
			FunctionNode *pDeref;
			pDeref = new FunctionNode(new StringNode(_T("[]")));
			pDeref->AddParam(new NumberNode(m_token.number.n));
			if (!NextToken())
			{
				delete pDeref;
				return NULL;
			}
			return pDeref;
		}

		case TokenLeftPar:
			if (!NextToken())
				return false;
			pNode = ParseStatement();
			if (m_token.type != TokenRightPar)
			{
				delete pNode;
				pNode = NULL;
			}
			else if (!NextToken())
			{
				delete pNode;
				return false;
			}
			return pNode;
	
		case TokenNeg:
			if (!NextToken())
				return NULL;
			pNode = ParseStatement();
			if (pNode != NULL)
			{
				pNode = new UnaryNegNode(pNode);
			}
			return pNode;

		default:
			return NULL;
	}
}


TreeNode * FrontEnd::ParseStatement()
{
	return ParseLogicalOrOp(ParseLogicalAndTerm());
}


TreeNode * FrontEnd::ParseLogicalAndTerm()
{
	return ParseLogicalAndOp(ParseRelationalTerm());
}


TreeNode * FrontEnd::ParseRelationalTerm()
{
	return ParseRelationalOp(ParseOperand());
}


TreeNode * FrontEnd::ParseRelationalOp(TreeNode *pValue)
{
	TreeNode *pValue2;
	TokenClass optype = m_token.type;
	
	switch (m_token.type)
	{
		case TokenEq:
		case TokenNotEq:
		case TokenLt:
		case TokenGt:
			if (!NextToken())
				return NULL;
			pValue2 = ParseOperand();
			if (!pValue2)
				return NULL;
			return ParseRelationalOp(NewBinaryOp(optype, pValue, pValue2));

		default:
			return pValue;
	}
}


TreeNode * FrontEnd::NewBinaryOp(
	TokenClass tt,
	TreeNode *pLeft,
	TreeNode *pRight
)
{
	switch (tt)
	{
		case TokenEq:
			return new EqualNode(pLeft, pRight);

		case TokenNotEq:
			return new NotEqualNode(pLeft, pRight);

		case TokenLt:
			return new LessThanNode(pLeft, pRight);

		case TokenGt:
			return new GreaterThanNode(pLeft, pRight);

		case TokenAnd:
			return new LogicalAndNode(pLeft, pRight);

		case TokenOr:
			return new LogicalOrNode(pLeft, pRight);
		
		default:
			_ASSERTE(0);
	}

	return NULL;
}


TreeNode * FrontEnd::ParseLogicalAndOp(TreeNode *pValue)
{
	TreeNode *pValue2;
	
	switch (m_token.type)
	{
		case TokenAnd:
			if (!NextToken())
				return NULL;
			pValue2 = ParseRelationalTerm();
			if (!pValue2)
				return NULL;
			return ParseLogicalAndOp(NewBinaryOp(TokenAnd, pValue, pValue2));

		default:
			return pValue;
	}
}


TreeNode * FrontEnd::ParseLogicalOrOp(TreeNode *pValue)
{
	TreeNode *pValue2;
	
	switch (m_token.type)
	{
		case TokenOr:
			if (!NextToken())
				return NULL;
			pValue2 = ParseLogicalAndTerm();
			if (!pValue2)
				return NULL;
			return ParseLogicalOrOp(NewBinaryOp(TokenOr, pValue, pValue2));

		default:
			return pValue;
	}
}


bool FrontEnd::NextToken()
{
	m_pLexan->NextToken(m_token);

	if (m_token.type == TokenError)
	{
		switch (m_token.error.code)
		{
			case LexCharExpected:
				Error(_T("'%c' expected"), m_token.error.ch);
				break;

			case LexUnexpected:
				Error(_T("unexpected char '%c'"), m_token.error.ch);
				break;

			case LexNumberExpected:
				Error(_T("number expected"));
				break;

			default:
				_ASSERTE(0);
		}

		return false;
	}

	return true;
}


void FrontEnd::ErrorV(const _TCHAR *pszFmt, va_list ap)
{
	delete m_pszError;

	int cch = _vsctprintf(pszFmt, ap) + 1;

	m_pszError = new _TCHAR[cch];
	_vstprintf_s(m_pszError, cch, pszFmt, ap);
}


////////////////////////////////////////////////////////////////////////////////


bool FunctionNode::Compile(ByteCode &b, class FrontEnd &f)
{
	int iFunction = f.LookupFunction(*this);
	if (iFunction >= 0)
	{		
		if (m_cParams > 0)
		{
			int i = m_cParams;
			do
			{
				--i;
				if (!m_pParams[i]->Compile(b, f))
				{
					return false;
				}
			} while (i);
		}

		b.Put(OpCallFunc);
		b.Put(iFunction);
		
		return true;
	}

	return false;
}


////////////////////////////////////////////////////////////////////////////////


void ByteCode::Clear()
{
	delete m_pCode;
	m_len = 0;
	m_alloc = 0;
}


bool ByteCode::Put(unsigned u)
{
	if (ReAlloc(m_len + 1))
	{
		m_pCode[m_len] = u;
		++m_len;
		return true;
	}

	return false;
}


bool ByteCode::Puts(const _TCHAR *s, size_t len)
{
	unsigned size;

	size = (unsigned)(((len + 1) * sizeof(_TCHAR) + sizeof(unsigned) - 1) / sizeof(unsigned) + 1);
	if (ReAlloc(m_len + size))
	{
		m_pCode[m_len++] = size--;
		memcpy(m_pCode + m_len, s, len * sizeof(_TCHAR));
		*(((_TCHAR *)(m_pCode + m_len)) + len) = 0;
		m_len += size;
		return true;
	}

	return false;
}


bool ByteCode::ReAlloc(size_t newSize)
{
	if (newSize <= m_alloc)
		return true;

	size_t alignedSize = (newSize + 0xFF) & ~0xFF;
	unsigned *pCode = new unsigned[alignedSize];
	
	if (m_pCode != NULL)
	{
		memcpy(pCode, m_pCode, m_len * sizeof(unsigned));
	}
	
	memset(pCode + m_len, 0, (alignedSize - m_len) * sizeof(unsigned));

	m_alloc = alignedSize;
	delete [] m_pCode;
	m_pCode = pCode;

	return true;
}


////////////////////////////////////////////////////////////////////////////////


bool Stack::AllocSlot(size_t newDepth)
{
	if (newDepth <= m_alloc)
		return true;

	size_t alignedDepth = (newDepth + 0x0F) & ~0x0F;
	StackSlot *pSlots = new StackSlot[alignedDepth];
	
	if (m_pSlots != NULL)
	{
		memcpy(pSlots, m_pSlots, m_i * sizeof(StackSlot));
	}
	
	memset(pSlots + m_i, 0, (alignedDepth - m_i) * sizeof(StackSlot));

	m_alloc = alignedDepth;
	delete [] m_pSlots;
	m_pSlots = pSlots;

	return true;
}


////////////////////////////////////////////////////////////////////////////////


bool VirtualMachine::Execute(const ByteCode &b)
{
	size_t i = 0;
	size_t len;
	
	m_stack.Reset();
	len = b.GetLength();

	while (i < len)
	{
		switch (b[i])
		{
			case OpNoop:
				break;

			case OpPushNum:
				m_stack.PushNumber(b[++i]);
				break;

			case OpPushString:
			{
				size_t size = b[i + 1];
				m_stack.PushString(b.Gets(i + 2));
				i += size;
				break;
			}

			case OpEq:
			case OpNotEq:
			case OpLt:
			case OpGt:
				if (!ExecRelationalOp(b[i]))
				{
					return false;
				}
				break;

			case OpAnd:
			case OpOr:
				if (!ExecLogicalOp(b[i]))
				{
					return false;
				}
				break;

			case OpCallFunc:
			{
				int iFunction = b[++i];
				if (!m_pFn)
				{
					return false;
				}
				if (m_pFn->Call(iFunction, m_stack) < 0)
				{
					return false;
				}
				break;
			}

			case OpNeg:
			{
				int val;
				if (!ToNumber(val))
				{
					return false;	
				}
				if (!m_stack.PushNumber(!val))
				{
					return false;
				}
				break;
			}

			default:
				_ASSERTE(0);
				return false;
		}
		
		++i;
	}

	return true;
}


bool VirtualMachine::ToNumber(const StackSlot &slot, int &n)
{
	if (slot.type == SlotNumber)
	{
		n = slot.n;
		return true;
	}
	else if (slot.type == SlotString && slot.s[0] != 0 && slot.s[1] == 0)
	{
		n = *slot.s;
		return true;
	}

	return false;
}


bool VirtualMachine::ToNumber(int &n)
{
	StackSlot slot;

	if (m_stack.Pop(slot))
	{
		return ToNumber(slot, n);	
	}

	return false;
}


bool VirtualMachine::ToString(const StackSlot &slot, const _TCHAR * &s)
{
	if (slot.type == SlotString)
	{
		s = slot.s;
		return true;
	}

	return false;
}


bool VirtualMachine::ToString(const _TCHAR * &s)
{
	StackSlot slot;

	if (m_stack.Pop(slot))
	{
		return ToString(slot, s);
	}

	return false;
}


bool VirtualMachine::ExecRelationalOp(unsigned opcode)
{
	StackSlot slotLeft, slotRight;

	if (!m_stack.Pop(slotRight))
	{
		return false;
	}

	if (!m_stack.Pop(slotLeft))
	{
		return false;
	}

	if (slotLeft.type == SlotNumber)
	{
		int nRight;
		int nLeft;

		nLeft = slotLeft.n;
		if (ToNumber(slotRight, nRight))
		{
			return ExecRelationalOpNum(opcode, nLeft, nRight);		
		}
	}
	else
	{
		const _TCHAR *sLeft;
		const _TCHAR *sRight;
		
		_ASSERT(slotLeft.type == SlotString);
		
		sLeft = slotLeft.s;
		if (ToString(slotRight, sRight))
		{
			return ExecRelationalOpStr(opcode, sLeft, sRight);
		}
	}
	
	return false;
}


bool VirtualMachine::ExecRelationalOpNum(unsigned opcode, int nLeft, int nRight)
{
	switch (opcode)
	{
		case OpEq:
			return m_stack.PushNumber(nLeft == nRight);

		case OpNotEq:
			return m_stack.PushNumber(nLeft != nRight);

		case OpLt:
			return m_stack.PushNumber(nLeft < nRight);

		case OpGt:
			return m_stack.PushNumber(nLeft > nRight);

		default:
			_ASSERTE(0);
	}

	return false;
}


bool VirtualMachine::ExecRelationalOpStr(
	unsigned opcode,
	const _TCHAR *sLeft,
	const _TCHAR *sRight
)
{
	int cmp = _tcsicmp(sLeft, sRight);

	switch (opcode)
	{
		case OpEq:
			return m_stack.PushNumber(cmp == 0);

		case OpNotEq:
			return m_stack.PushNumber(cmp != 0);

		case OpLt:
			return m_stack.PushNumber(cmp < 0);

		case OpGt:
			return m_stack.PushNumber(cmp > 0);

		default:
			_ASSERTE(0);
	}

	return false;
}


bool VirtualMachine::ExecLogicalOp(unsigned opcode)
{
	int nRight;
	int nLeft;

	if (ToNumber(nRight))
	{
		if (ToNumber(nLeft))
		{
			switch (opcode)
			{
				case OpAnd:
					return m_stack.PushNumber(nLeft && nRight);

				case OpOr:
					return m_stack.PushNumber(nLeft || nRight);

				default:
					_ASSERTE(0);
			}
		}
	}

	return false;
}
