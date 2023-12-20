#pragma once


#include "coll.h"


class CCryptEntry
{
protected:
	PTSTR m_pszKey;
	BYTE *m_pEncrypted;
	int m_nLen;
	bool m_bRemoved;

	void Initialize(PCTSTR pszKey, BYTE *pEncrypted, int nLen);
	void Free();

	CCryptEntry& operator= (const CCryptEntry &);
public:
	CCryptEntry(PCTSTR pszKey, BYTE *pEncrypted, int nLen);
	~CCryptEntry();
	CCryptEntry(const CCryptEntry &);

	PCTSTR GetKey() const
	{
		return m_pszKey;
	}

	void SetEncrypted(BYTE *pEncrypted, int nLen);

	const BYTE * GetEncrypted() const
	{
		return m_pEncrypted;
	}

	int GetEncryptedLen() const
	{
		return m_nLen;
	}

	void Remove()
	{
		m_bRemoved = true;
	}

	bool IsRemoved() const
	{
		return m_bRemoved;
	}
};


class CCryptConfig
{
protected:
	ListT<CCryptEntry> m_list;

	POSITION FindEntry(PCTSTR pszKey);

	HRESULT CopyPassword(POSITION posSrcKey, PCTSTR pszDstKey);
	HRESULT DeletePassword(POSITION posKey);
	HRESULT SetEncrypted(PCTSTR pszKey, BYTE *pEncrypted, int nLen);

public:
	CCryptConfig();
	~CCryptConfig();
	
	HRESULT SavePassword(
		__in PCTSTR pszKey,
		__in PCTSTR pszPassword
	);

	HRESULT LoadPassword(
		__in PCTSTR pszKey,
		__out_ecount(nMaxLen) PTSTR pszPassword,
		__in int nMaxLen,
		__in bool bShowGui
	);

	HRESULT CopyPassword(
		__in PCTSTR pszSrcKey,
		__in PCTSTR pszDstKey
	);

	HRESULT MovePassword(
		__in PCTSTR pszSrcKey,
		__in PCTSTR pszDstKey
	);
	
	HRESULT DeletePassword(
		__in PCTSTR pszKey
	);

	HRESULT Save(HKEY hKey, CSalamanderRegistryAbstract *registry);
	HRESULT Load(HKEY hKey, CSalamanderRegistryAbstract *registry);

	int GetItemCount() const
	{
		return (int)m_list.size();
	}
};


#define TCCRYPT_SAVE_PASSWORD			1
#define TCCRYPT_LOAD_PASSWORD			2
#define TCCRYPT_LOAD_PASSWORD_NO_UI		3
#define TCCRYPT_COPY_PASSWORD			4
#define TCCRYPT_MOVE_PASSWORD			5
#define TCCRYPT_DELETE_PASSWORD			6

/// Could not write password to password store.
#define TCCRYPT_E_WRITE				__HRESULT_FROM_WIN32(ERROR_WRITE_FAULT)

/// Password not found in password store.
#define TCCRYPT_E_NOTFOUND			__HRESULT_FROM_WIN32(ERROR_NOT_FOUND)

/// No master password entered yet.
#define TCCRYPT_E_MASTERPASS_NOT_ENTERED	__HRESULT_FROM_WIN32(ERROR_PASSWORD_EXPIRED)

HRESULT WINAPI CryptProc(
	int nMode,
	PCTSTR pszName,
	PTSTR pszPassword,
	int nMaxLen
);


#define TCCRYPTOPT_MASTERPASS_SET		1

int WINAPI CryptGetFlags();
