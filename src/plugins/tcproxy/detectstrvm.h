#pragma once

#include <stdarg.h>


namespace DetectString
{


#define DUMP_VM_TREE


/// Token type.
enum TokenClass
{
	TokenInvalid,	// invalid token
	TokenIdent,	// some identifier
	TokenString,	// "string"
	TokenNumber,	// number
	TokenDeref,	// array operator [NN]
	TokenEq,	// equal =
	TokenNotEq,	// not equal !=
	TokenLt,	// less than <
	TokenGt,	// greater than >
	TokenNeg,	// negate !
	TokenAnd,	// logical and &
	TokenOr,	// logical or |
	TokenLeftPar,	// left parenthesis (
	TokenRightPar,	// right parenthesis )
	TokenError,	// error occured
	TokenTerminate,	// end of parsing
};


/// Lexical analyzer error code.
enum LexError
{
	LexOk,
	LexCharExpected,
	LexUnexpected,
	LexNumberExpected
};


/// Token representation.
struct Token
{
	TokenClass type;
	union
	{
		struct
		{
			const _TCHAR *s;
			size_t len;
		} string;

		struct
		{
			int n;
		} number;

		struct
		{
			LexError code;
			_TCHAR ch;
		} error;
	};
};


/// Lexical Analyzer
class Lexan
{
protected:
	const _TCHAR *m_p;

public:
	Lexan()
	{
		Initialize(NULL);
	}
	
	Lexan(const _TCHAR *s)
	{
		Initialize(s);
	}

	void Initialize(const _TCHAR *s)
	{
		m_p = s;
	}

	void NextToken(Token &t);
};


/// Compiled byte code representation.
class ByteCode
{
protected:
	unsigned *m_pCode;
	size_t m_len;
	size_t m_alloc;

	ByteCode(const ByteCode &);

	bool ReAlloc(size_t newSize);
public:

	ByteCode()
	{
		m_pCode = NULL;
		m_len = 0;
		m_alloc = 0;
	}

	~ByteCode()
	{
		delete [] m_pCode;
	}

	void Clear();
	bool Put(unsigned u);
	bool Puts(const _TCHAR *s, size_t len);

	size_t GetLength() const
	{
		return m_len;
	}

	unsigned operator[] (size_t i) const
	{
		return m_pCode[i];
	}

	const _TCHAR * Gets(size_t i) const
	{
		return (_TCHAR *)&m_pCode[i];
	}
};


#ifdef DUMP_VM_TREE
void Indent(int nLevel);
#endif


/// Operation code.
enum OpCode
{
	OpNoop,
	OpPushNum,
	OpPushString,
	OpCallFunc,
	OpEq,
	OpNotEq,
	OpLt,
	OpGt,
	OpNeg,
	OpAnd,
	OpOr,
};


enum StackSlotType
{
	SlotNumber,
	SlotString,
};	


struct StackSlot
{
	StackSlotType type;
	union
	{
		int n;
		const _TCHAR *s;
	};
};


/// Base node for the intermediate code tree representation.
class TreeNode
{
public:
	virtual ~TreeNode()
	{
	}

	virtual bool Compile(ByteCode &b, class FrontEnd &f) = 0;

#ifdef DUMP_VM_TREE
	virtual void Dump(int nIndent) = 0;
#endif
};


/// Base node for unary operators.
class UnaryOpNode : public TreeNode
{
protected:
	TreeNode *m_pValue;

public:
	UnaryOpNode(TreeNode *pValue)
	{
		m_pValue = pValue;
	}

	virtual bool Compile(ByteCode &b, class FrontEnd &f)
	{
		return m_pValue->Compile(b, f);
	}

	virtual ~UnaryOpNode()
	{
		delete m_pValue;
	}
};


/// Logical negation node.
class UnaryNegNode : public UnaryOpNode
{
public:
	UnaryNegNode(TreeNode *pNode) :
		UnaryOpNode(pNode)
	{		
	}

	virtual bool Compile(ByteCode &b, class FrontEnd &f)
	{
		bool ok = UnaryOpNode::Compile(b, f);
		if (ok)
		{
			b.Put(OpNeg);
		}
		return ok;
	}

#ifdef DUMP_VM_TREE
	virtual void Dump(int nIndent)
	{
		Indent(nIndent);
		_tprintf(_T("NEG\n"));
		m_pValue->Dump(nIndent + 1);
	}
#endif
};


/// Base node for binary operators.
class BinaryOpNode : public TreeNode
{
protected:
	TreeNode *m_pLeft;
	TreeNode *m_pRight;

public:
	BinaryOpNode(TreeNode *pLeft, TreeNode *pRight)
	{
		m_pLeft = pLeft;
		m_pRight = pRight;
	}

	virtual ~BinaryOpNode()
	{
		delete m_pLeft;
		delete m_pRight;
	}
};


/// Base class for logical operators.
class LogicalOpNode : public BinaryOpNode
{
public:
	LogicalOpNode(TreeNode *pLeft, TreeNode *pRight) :
		BinaryOpNode(pLeft, pRight)
	{
	}

	virtual bool Compile(ByteCode &b, class FrontEnd &f)
	{
		bool ok = m_pLeft->Compile(b, f);
		if (ok)
		{
			ok = m_pRight->Compile(b, f);
		}
		return ok;
	}
};


/// Logical OR node.
class LogicalOrNode : public LogicalOpNode
{
public:
	LogicalOrNode(TreeNode *pLeft, TreeNode *pRight) :
		LogicalOpNode(pLeft, pRight)
	{
	}

	virtual bool Compile(ByteCode &b, class FrontEnd &f)
	{
		bool ok = LogicalOpNode::Compile(b, f);
		if (ok)
		{
			b.Put(OpOr);
		}
		return ok;
	}

#ifdef DUMP_VM_TREE
	virtual void Dump(int nIndent)
	{
		Indent(nIndent);
		_tprintf(_T("OR\n"));
		m_pLeft->Dump(nIndent + 1);
		m_pRight->Dump(nIndent + 1);
	}
#endif
};


/// Logical AND node.
class LogicalAndNode : public LogicalOpNode
{
public:
	LogicalAndNode(TreeNode *pLeft, TreeNode *pRight) :
		LogicalOpNode(pLeft, pRight)
	{
	}

	virtual bool Compile(ByteCode &b, class FrontEnd &f)
	{
		bool ok = LogicalOpNode::Compile(b, f);
		if (ok)
		{
			b.Put(OpAnd);
		}
		return ok;
	}

#ifdef DUMP_VM_TREE
	virtual void Dump(int nIndent)
	{
		Indent(nIndent);
		_tprintf(_T("AND\n"));
		m_pLeft->Dump(nIndent + 1);
		m_pRight->Dump(nIndent + 1);
	}
#endif
};


/// Base class for relational operators.
class RelationalOpNode : public BinaryOpNode
{
public:
	RelationalOpNode(TreeNode *pLeft, TreeNode *pRight) :
		BinaryOpNode(pLeft, pRight)
	{
	}

	virtual bool Compile(ByteCode &b, class FrontEnd &f)
	{
		bool ok = m_pLeft->Compile(b, f);
		if (ok)
		{
			ok = m_pRight->Compile(b, f);
		}
		return ok;
	}
};


/// Equal node.
class EqualNode : public RelationalOpNode
{
public:
	EqualNode(TreeNode *pLeft, TreeNode *pRight) :
		RelationalOpNode(pLeft, pRight)
	{
	}

	virtual bool Compile(ByteCode &b, class FrontEnd &f)
	{	
		bool ok = RelationalOpNode::Compile(b, f);
		if (ok)
		{
			b.Put(OpEq);
		}
		return ok;
	}

#ifdef DUMP_VM_TREE
	virtual void Dump(int nIndent)
	{
		Indent(nIndent);
		_tprintf(_T("EQ\n"));
		m_pLeft->Dump(nIndent + 1);
		m_pRight->Dump(nIndent + 1);
	}
#endif
};


/// Not equal node.
class NotEqualNode : public RelationalOpNode
{
public:
	NotEqualNode(TreeNode *pLeft, TreeNode *pRight) :
		RelationalOpNode(pLeft, pRight)
	{
	}

	virtual bool Compile(ByteCode &b, class FrontEnd &f)
	{	
		bool ok = RelationalOpNode::Compile(b, f);
		if (ok)
		{
			b.Put(OpNotEq);
		}
		return ok;
	}

#ifdef DUMP_VM_TREE
	virtual void Dump(int nIndent)
	{
		Indent(nIndent);
		_tprintf(_T("N EQ\n"));
		m_pLeft->Dump(nIndent + 1);
		m_pRight->Dump(nIndent + 1);
	}
#endif
};


/// Less than node.
class LessThanNode : public RelationalOpNode
{
public:
	LessThanNode(TreeNode *pLeft, TreeNode *pRight) :
		RelationalOpNode(pLeft, pRight)
	{
	}

	virtual bool Compile(ByteCode &b, class FrontEnd &f)
	{	
		bool ok = RelationalOpNode::Compile(b, f);
		if (ok)
		{
			b.Put(OpLt);
		}
		return ok;
	}

#ifdef DUMP_VM_TREE
	virtual void Dump(int nIndent)
	{
		Indent(nIndent);
		_tprintf(_T("LT\n"));
		m_pLeft->Dump(nIndent + 1);
		m_pRight->Dump(nIndent + 1);
	}
#endif
};


/// Greater than node.
class GreaterThanNode : public RelationalOpNode
{
public:
	GreaterThanNode(TreeNode *pLeft, TreeNode *pRight) :
		RelationalOpNode(pLeft, pRight)
	{
	}

	virtual bool Compile(ByteCode &b, class FrontEnd &f)
	{	
		bool ok = RelationalOpNode::Compile(b, f);
		if (ok)
		{
			b.Put(OpGt);
		}
		return ok;
	}

#ifdef DUMP_VM_TREE
	virtual void Dump(int nIndent)
	{
		Indent(nIndent);
		_tprintf(_T("GT\n"));
		m_pLeft->Dump(nIndent + 1);
		m_pRight->Dump(nIndent + 1);
	}
#endif
};


/// Node representing a number.
class NumberNode : public TreeNode
{
protected:
	int m_n;

public:
	NumberNode(int n)
	{
		m_n = n;
	}

	virtual bool Compile(ByteCode &b, class FrontEnd &f)
	{
		b.Put(OpPushNum);
		b.Put(m_n);
		return true;
	}

#ifdef DUMP_VM_TREE
	virtual void Dump(int nIndent)
	{
		Indent(nIndent);
		_tprintf(_T("num: %d\n"), m_n);
	}
#endif
};


/// Node representing a string.
class StringNode : public TreeNode
{
protected:
	_TCHAR *m_s;
	size_t m_len;

	void Initialize(const _TCHAR *s, size_t len)
	{
		m_len = len;
		m_s = new _TCHAR[len + 1];		
		memcpy(m_s, s, len * sizeof(_TCHAR));
		m_s[len] = _T('\0');
	}

public:
	StringNode(const _TCHAR *s, size_t len)
	{
		Initialize(s, len);
	}

	StringNode(const _TCHAR *s)
	{
		Initialize(s, _tcslen(s));
	}

	virtual ~StringNode()
	{
		delete m_s;
	}

	const _TCHAR * GetCStr() const
	{
		return m_s;
	}

	virtual bool Compile(ByteCode &b, class FrontEnd &f)
	{
		b.Put(OpPushString);
		b.Puts(m_s, m_len);
		return true;
	}

#ifdef DUMP_VM_TREE
	virtual void Dump(int nIndent)
	{
		Indent(nIndent);
		_tprintf(_T("str: '%s'\n"), m_s);
	}
#endif
};


class FunctionNode : public TreeNode
{
protected:
	StringNode *m_pName;
	TreeNode *m_pParams[1];
	int m_cParams;

public:
	FunctionNode(StringNode *pName)
	{
		m_pName = pName;
		memset(m_pParams, 0, sizeof(m_pParams));
		m_cParams = 0;
	}

	virtual ~FunctionNode()
	{
		delete m_pName;
		for (int i = 0; i < m_cParams; i++)
		{
			delete m_pParams[i];
		}
	}

	void AddParam(TreeNode *pParam)
	{
		if (m_cParams < sizeof(m_pParams)/sizeof(TreeNode *))
		{
			m_pParams[m_cParams++] = pParam;
		}
	}

	const _TCHAR * GetName() const
	{
		return m_pName->GetCStr();
	}

	virtual bool Compile(ByteCode &b, class FrontEnd &f);

#ifdef DUMP_VM_TREE
	virtual void Dump(int nIndent)
	{
		Indent(nIndent);
		_tprintf(_T("FUNC\n"));
		m_pName->Dump(nIndent + 1);
		for (int i = 0; i < m_cParams; i++)
		{
			m_pParams[i]->Dump(nIndent + 1);
		}
	}
#endif
};


enum FunctionLookupResult
{
	FnUnknown = -1,
	FnNotEnoughParams = -2,
	FnTooManyParams = -3,
	FnParamMismatch = -4
};


/// Finds function and returns it's index.
class __declspec(novtable) FunctionLookupTable
{
public:
	virtual int LookupFunction(const FunctionNode &fn) = 0;
};


class FrontEnd
{
protected:
	TreeNode *m_pRoot;
	Lexan *m_pLexan;
	Token m_token;
	_TCHAR *m_pszError;
	FunctionLookupTable *m_pFnLookup;

	TreeNode * ParseStatement();
	TreeNode * ParseOperand();
	TreeNode * ParseOperator();
	TreeNode * ParseRelationalOp(TreeNode *pValue);
	TreeNode * ParseLogicalAndOp(TreeNode *pValue);
	TreeNode * ParseLogicalOrOp(TreeNode *pValue);
	TreeNode * ParseLogicalAndTerm();
	TreeNode * ParseRelationalTerm();
	
	static TreeNode * NewBinaryOp(
		TokenClass tt,
		TreeNode *pLeft,
		TreeNode *pRight);
	
	bool NextToken();

	void ErrorV(const _TCHAR *pszFmt, va_list ap);
	void Error(const _TCHAR *pszFmt, ...)
	{
		va_list ap;
		va_start(ap, pszFmt);
		ErrorV(pszFmt, ap);
		va_end(ap);
	}

	void Initialize(Lexan *l)
	{
		m_pRoot = NULL;
		m_pLexan = l;
		m_pszError = NULL;
		m_pFnLookup = NULL;
	}

public:
	FrontEnd()
	{
		Initialize(NULL);
	}
	
	FrontEnd(Lexan &l)
	{
		Initialize(&l);
	}

	~FrontEnd()
	{
		delete m_pRoot;
		delete [] m_pszError;
	}

	bool Parse();
	
	bool Parse(Lexan &l)
	{
		m_pLexan = &l;
		return Parse();
	}

	const _TCHAR * GetErrorDescription() const
	{
		return m_pszError;
	}

	bool Compile(ByteCode &b)
	{
		b.Clear();
		if (m_pRoot)
			return m_pRoot->Compile(b, *this);
		return true;
	}

	void SetFunctionLookupTable(FunctionLookupTable *pFnLookup)
	{
		m_pFnLookup = pFnLookup;
	}

	int LookupFunction(FunctionNode &fn)
	{
		if (m_pFnLookup)
			return m_pFnLookup->LookupFunction(fn);

		return FnUnknown;
	}

#ifdef DUMP_VM_TREE
	void Dump()
	{
		if (m_pRoot)
			m_pRoot->Dump(0);
	}
#endif
};


class Stack
{
protected:
	StackSlot *m_pSlots;
	size_t m_i;
	size_t m_alloc;
#ifdef _DEBUG
	size_t m_maxi;
#endif

	bool AllocSlot(size_t newDepth);
	
	bool AllocSlot()
	{
		return AllocSlot(m_i + 1);
	}
	
public:
	Stack()
	{
		m_pSlots = NULL;
		m_i = 0;
#ifdef _DEBUG
		m_maxi = 0;
#endif
		m_alloc = 0;
	}

	~Stack()
	{
		delete [] m_pSlots;
	}
	
	size_t GetDepth() const
	{
		return m_i;
	}

#ifdef _DEBUG
	size_t GetMaxDepth() const
	{
		return m_maxi;
	}
#endif

	bool Pop(StackSlot &slot)
	{
		if (m_i > 0)
		{
			slot = m_pSlots[--m_i];
			return true;
		}

		return false;
	}

	bool Peek(StackSlot &slot)
	{
		if (m_i > 0)
		{
			slot = m_pSlots[m_i - 1];
			return true;
		}

		return false;
	}

	bool PushNumber(int n)
	{
		if (AllocSlot())
		{
#ifdef _DEBUG
			if (m_i > m_maxi)
			{
				m_maxi = m_i + 1;
			}
#endif
			m_pSlots[m_i].type = SlotNumber;
			m_pSlots[m_i].n = n;
			++m_i;
			return true;
		}
		return false;
	}

	bool PushString(const _TCHAR *s)
	{
		if (AllocSlot())
		{
			m_pSlots[m_i].type = SlotString;
			m_pSlots[m_i].s = s;
			++m_i;
			return true;
		}
		return false;
	}

	void Reset()
	{
		m_i = 0;
	}
};


class __declspec(novtable) FunctionTable
{
public:
	virtual int Call(int iFunction, Stack &stack) = 0;
};


/// Virtual machine executing the bytecode.
class VirtualMachine
{
protected:
	Stack m_stack;
	FunctionTable *m_pFn;

	bool ToNumber(int &n);
	bool ToNumber(const StackSlot &slot, int &n);
	bool ToString(const _TCHAR * &s);
	bool ToString(const StackSlot &slot, const _TCHAR * &s);
	bool ExecRelationalOp(unsigned opcode);
	bool ExecRelationalOpNum(unsigned opcode, int nLeft, int nRight);
	bool ExecRelationalOpStr(unsigned opcode, const _TCHAR *sLeft, const _TCHAR *sRight);
	bool ExecLogicalOp(unsigned opcode);

public:
	VirtualMachine()
	{
		m_pFn = NULL;
	}
	
	void SetFunctionTable(FunctionTable *pFn)
	{
		m_pFn = pFn;
	}
	
	bool Execute(const ByteCode &b);
	
	bool GetResult(StackSlot &result)
	{
		if (m_stack.GetDepth() == 1)
		{
			return m_stack.Peek(result);
		}

		return false;
	}

#ifdef _DEBUG
	size_t GetStackMaxDepth() const
	{
		return m_stack.GetMaxDepth();
	}
#endif
};


};
