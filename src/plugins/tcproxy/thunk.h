/*
	Total Commander Proxy Plugin for Altap Salamander

	Copyright (c) 2007-2013 Milan Kase <manison@manison.cz>

	thunk.h
	Contains thunking code for callbacks to class member methods.
*/

#pragma once


/// Frees the thunk pool effectively deleting all allocated thunks.
extern void WINAPI FreeThunkPool(void);

// Infrastructure, do not call directly.
void * WINAPI AllocThunk(DWORD size);
void WINAPI FreeThunk(void *pThunk);


#if defined(_M_IX86)

// On x86 thicall stores this pointer in ECX, other arguments on the stack
// like stdcall (unless variable arguments, in that case like cdecl).

#pragma pack(push, 1)
struct ThisCallThunk
{
	UINT8 m_mov;		// mov ecx, pThis
	UINT32 m_this;
	UINT8 m_jmp;		// jmp relproc
	UINT32 m_relproc;

	void * Init(UINT_PTR pProc, UINT cArgs, void *pThis)
	{
		UNREFERENCED_PARAMETER(cArgs);

		m_mov = 0xB9;	// mov ecx, imm32
		m_this = PtrToUint(pThis); // imm32
		m_jmp = 0xE9; // jmp rel32
		m_relproc = UINT32((INT_PTR)pProc - ((INT_PTR)this + sizeof(ThisCallThunk)));
		FlushInstructionCache(GetCurrentProcess(), this, sizeof(ThisCallThunk));
		return this;
	}

	void * operator new(size_t size)
	{
		return AllocThunk(size);
	}

	void operator delete(void * pThunk)
	{
		FreeThunk(pThunk);
	}
};
#pragma pack(pop)

#elif defined(_M_AMD64)

// On x86-64 (AMD64) all calling conventions use registers RCX, RDX, R8 and R9
// for first four integer arguments. If more arguments are needed, they are
// pushed onto the stack. This is quite challenge for this thunk, since we
// must move register contents around. For now ve only support thunking
// functions with up to 3 integer arguments.
#pragma pack(push, 1)
struct ThisCallThunk
{
	UINT32 m_movArg2; // mov r9, r8 + nop
	UINT32 m_movArg1; // mov r8, rdx + nop
	UINT32 m_movArg0; // mov rdx, rcx + nop
	UINT16 m_movRcxOpCode; // mov rcx, pThis
	UINT64 m_movRcxImm;
	UINT16 m_movRaxOpCode; // mov rax, proc
	UINT64 m_movRaxImm;
	UINT16 m_jmpRax; // jmp proc

	void * Init(UINT_PTR pProc, UINT cArgs, void *pThis)
	{
		assert(cArgs < 4);
		m_movArg2 = 0x90C1894D; // 0x4D, 0x89, 0xC1, 0x90
		m_movArg1 = 0x90D08949; // 0x49, 0x89, 0xD0, 0x90
		m_movArg0 = 0x90CA8948; // 0x48, 0x89, 0xCA, 0x90
		m_movRcxOpCode = 0xB948; // 0x48, 0xB9
		m_movRcxImm = (UINT64)pThis;
		m_movRaxOpCode = 0xB848; // 0x48, 0xB8
		m_movRaxImm = (UINT64)pProc;
		m_jmpRax = 0xE0FF; // 0xFF, 0xE0
		BYTE *pCodeStart = reinterpret_cast<BYTE *>(this) + (3 - cArgs) * sizeof(UINT32);
		SIZE_T cbThunk = sizeof(ThisCallThunk)-(pCodeStart - reinterpret_cast<BYTE *>(this));
		FlushInstructionCache(GetCurrentProcess(), pCodeStart, cbThunk);
		return pCodeStart;
	}

	void * operator new(size_t size)
	{
		return AllocThunk(static_cast<DWORD>(size));
	}

	void operator delete(void * pThunk)
	{
		FreeThunk(pThunk);
	}
};
#pragma pack(pop)

#endif
