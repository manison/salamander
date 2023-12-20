#include "precomp.h"
#include "globals.h"
#include "crypt.h"
#include "utils.h"


CCryptConfig g_oCryptConfig;


CCryptEntry::CCryptEntry(PCTSTR pszKey, BYTE *pEncrypted, int nLen)
{
	Initialize(pszKey, pEncrypted, nLen);
	m_bRemoved = false;
}


CCryptEntry::CCryptEntry(const CCryptEntry &e)
{
	Initialize(e.m_pszKey, e.m_pEncrypted, e.m_nLen < 0 ? e.m_nLen : -e.m_nLen);
	m_bRemoved = e.m_bRemoved;
}


CCryptEntry::~CCryptEntry()
{
	Free();
}


void CCryptEntry::Initialize(PCTSTR pszKey, BYTE *pEncrypted, int nLen)
{
	m_pszKey = SalamanderGeneral->DupStr(pszKey);
	if (nLen < 0)
	{
		nLen = -nLen;
		m_pEncrypted = (BYTE *)SalamanderGeneral->Alloc(nLen);
		memcpy(m_pEncrypted, pEncrypted, nLen);
	}
	else
	{
		m_pEncrypted = pEncrypted;
	}
	m_nLen = nLen;
}


void CCryptEntry::Free()
{
	if (m_pszKey != NULL)
	{
		SalamanderGeneral->Free(m_pszKey);
		m_pszKey = NULL;
	}

	if (m_pEncrypted != NULL)
	{
		SalamanderGeneral->Free(m_pEncrypted);
		m_pEncrypted = NULL;
		m_nLen = 0;
	}
}


void CCryptEntry::SetEncrypted(BYTE *pEncrypted, int nLen)
{
	if (m_pEncrypted != NULL)
	{
		SalamanderGeneral->Free(m_pEncrypted);
		m_pEncrypted = NULL;
		m_nLen = 0;
	}

	assert(nLen > 0);
	m_pEncrypted = pEncrypted;
	m_nLen = nLen;
	m_bRemoved = false;
}


////////////////////////////////////////////////////////////////////////////////


CCryptConfig::CCryptConfig()
{
}


CCryptConfig::~CCryptConfig()
{
}


HRESULT CCryptConfig::SavePassword(
	__in PCTSTR pszKey,
	__in PCTSTR pszPassword
)
{
	CSalamanderPasswordManagerAbstract *pPassMgr;

	assert(SalamanderVersion >= 29);
	
	pPassMgr = SalamanderGeneral->GetSalamanderPasswordManager();
	assert(pPassMgr != NULL);

	if (!pPassMgr->IsMasterPasswordSet())
	{
		if (!pPassMgr->IsUsingMasterPassword())
		{
			return E_NOTIMPL;
		}

		if (!pPassMgr->AskForMasterPassword(GetMsgBoxParentHWND()))
		{
			return E_ACCESSDENIED;
		}
	}

	BYTE *pEncrypted;
	int nLen;
	if (!pPassMgr->EncryptPassword(pszPassword, &pEncrypted, &nLen, TRUE))
	{
		assert(0);
		return E_FAIL;
	}

	return SetEncrypted(pszKey, pEncrypted, nLen);
}


HRESULT CCryptConfig::LoadPassword(
	__in PCTSTR pszKey,
	__out_ecount(nMaxLen) PTSTR pszPassword,
	__in int nMaxLen,
	__in bool bShowGui
)
{
	CSalamanderPasswordManagerAbstract *pPassMgr;

	assert(SalamanderVersion >= 29);
	
	pPassMgr = SalamanderGeneral->GetSalamanderPasswordManager();
	assert(pPassMgr != NULL);

	assert(nMaxLen > 0);
	if (nMaxLen <= 0)
	{
		return E_INVALIDARG;
	}

	POSITION pos = FindEntry(pszKey);
	if (pos == NULL)
	{
		return TCCRYPT_E_NOTFOUND;
	}

	if (!pPassMgr->IsMasterPasswordSet())
	{
		if (!pPassMgr->IsUsingMasterPassword())
		{
			return E_NOTIMPL;
		}

		if (bShowGui)
		{
			if (!pPassMgr->AskForMasterPassword(GetMsgBoxParentHWND()))
			{
				return E_ACCESSDENIED;
			}
		}
		else
		{
			return TCCRYPT_E_MASTERPASS_NOT_ENTERED;	
		}
	}

	PTSTR pszPasswordBuffer;
	int nPasswordLen;
	
	if (!pPassMgr->DecryptPassword(m_list.at(pos).GetEncrypted(),
		m_list.at(pos).GetEncryptedLen(), &pszPasswordBuffer))
	{
		return E_FAIL;
	}

	nPasswordLen = (int)_tcslen(pszPasswordBuffer);
	HRESULT hr;
	
	hr = StringCchCopyA(pszPassword, nMaxLen, pszPasswordBuffer);
	
	SecureZeroMemory(pszPasswordBuffer, nPasswordLen * sizeof(TCHAR));

	return hr;
}


HRESULT CCryptConfig::CopyPassword(
	__in PCTSTR pszSrcKey,
	__in PCTSTR pszDstKey
)
{
	POSITION pos;

	pos = FindEntry(pszSrcKey);
	if (pos == NULL)
	{
		return TCCRYPT_E_NOTFOUND;
	}
	
	return CopyPassword(pos, pszDstKey);
}


HRESULT CCryptConfig::MovePassword(
	__in PCTSTR pszSrcKey,
	__in PCTSTR pszDstKey
)
{
	HRESULT hr;
	POSITION pos;

	pos = FindEntry(pszSrcKey);
	if (pos == NULL)
	{
		return TCCRYPT_E_NOTFOUND;
	}

	hr = CopyPassword(pos, pszDstKey);
	if (SUCCEEDED(hr))
	{
		hr = DeletePassword(pos);
	}
	
	return hr;
}


HRESULT CCryptConfig::DeletePassword(
	__in PCTSTR pszKey
)
{
	POSITION pos;

	pos = FindEntry(pszKey);
	if (pos == NULL)
	{
		return TCCRYPT_E_NOTFOUND;
	}

	return DeletePassword(pos);
}


POSITION CCryptConfig::FindEntry(PCTSTR pszKey)
{
	POSITION pos;

	pos = m_list.begin();
	while (pos != m_list.end())
	{
		CCryptEntry &e = m_list.at(pos);
		if (_tcscmp(pszKey, e.GetKey()) == 0)
		{
			return pos;
		}
		
		pos = m_list.next(pos);
	}

	return NULL;
}


HRESULT CCryptConfig::SetEncrypted(PCTSTR pszKey, BYTE *pEncrypted, int nLen)
{
	POSITION pos = FindEntry(pszKey);
	if (pos != NULL)
	{
		m_list.at(pos).SetEncrypted(pEncrypted, nLen);
	}
	else
	{
		CCryptEntry oNewEntry(pszKey, pEncrypted, nLen);
		m_list.push_back(oNewEntry);
	}

	return S_OK;
}


HRESULT CCryptConfig::CopyPassword(POSITION posSrcKey, PCTSTR pszDstKey)
{
	assert(posSrcKey != NULL);

	CCryptEntry &oEntry = m_list.at(posSrcKey);

	return SetEncrypted(pszDstKey, const_cast<BYTE *>(oEntry.GetEncrypted()),
		oEntry.GetEncryptedLen());
}


HRESULT CCryptConfig::DeletePassword(POSITION posKey)
{
	assert(posKey != NULL);
	m_list.at(posKey).Remove();
	return S_OK;
}


HRESULT CCryptConfig::Save(HKEY hKey, CSalamanderRegistryAbstract *registry)
{
	POSITION pos = m_list.begin();
	BOOL res;

	while (pos != m_list.end())
	{
		CCryptEntry &oEntry = m_list.at(pos);

		if (oEntry.IsRemoved())
		{
			res = registry->DeleteValue(hKey, oEntry.GetKey());
		}
		else
		{
			res = registry->SetValue(hKey, oEntry.GetKey(), REG_BINARY, oEntry.GetEncrypted(), oEntry.GetEncryptedLen());
		}

		assert(res);
		
		pos = m_list.next(pos);
	}
	
	return S_OK;
}


HRESULT CCryptConfig::Load(HKEY hKey, CSalamanderRegistryAbstract *registry)
{
	LONG err = NO_ERROR;
	DWORD dwIndex;
	TCHAR szValueName[2048];
	DWORD cchValueName;
	DWORD dwType;
	DWORD cbData;
	
	m_list.clear();

	for (dwIndex = 0; err == NO_ERROR; dwIndex++)
	{
		cchValueName = COUNTOF(szValueName);
		cbData = 0;
		err = RegEnumValue(hKey, dwIndex, szValueName, &cchValueName,
			NULL, &dwType, NULL, &cbData);
		if ((err == NO_ERROR || err == ERROR_MORE_DATA) && dwType == REG_BINARY)
		{
			BYTE *pEncrypted = (BYTE *)SalamanderGeneral->Alloc(cbData);
			assert(pEncrypted != NULL);
			
			cchValueName = COUNTOF(szValueName);
			err = RegEnumValue(hKey, dwIndex, szValueName, &cchValueName,
				NULL, &dwType, pEncrypted, &cbData);
			if (err == NO_ERROR)
			{
				SetEncrypted(szValueName, pEncrypted, cbData);
			}
		}
	}

	return S_OK;
}


////////////////////////////////////////////////////////////////////////////////


int WINAPI CryptGetFlags()
{
	int nFlags = 0;
	
	assert(SalamanderVersion >= 29);

	CSalamanderPasswordManagerAbstract *pPassMgr;

	pPassMgr = SalamanderGeneral->GetSalamanderPasswordManager();
	assert(pPassMgr != NULL);

	if (pPassMgr->IsUsingMasterPassword())
	{
		nFlags |= TCCRYPTOPT_MASTERPASS_SET;
	}

	return nFlags;
}


HRESULT WINAPI CryptProc(
	int nMode,
	PCTSTR pszName,
	PTSTR pszPassword,
	int nMaxLen
)
{
	HRESULT hr;
	
	assert(SalamanderVersion >= 29);

	switch (nMode)
	{
		case TCCRYPT_SAVE_PASSWORD:
			hr = g_oCryptConfig.SavePassword(pszName, pszPassword);
			break;

		case TCCRYPT_LOAD_PASSWORD:
			hr = g_oCryptConfig.LoadPassword(pszName, pszPassword, nMaxLen, true);
			break;

		case TCCRYPT_LOAD_PASSWORD_NO_UI:
			hr = g_oCryptConfig.LoadPassword(pszName, pszPassword, nMaxLen, false);
			break;

		case TCCRYPT_COPY_PASSWORD:
			hr = g_oCryptConfig.CopyPassword(pszName, pszPassword);
			break;

		case TCCRYPT_MOVE_PASSWORD:
			hr = g_oCryptConfig.MovePassword(pszName, pszPassword);
			break;

		case TCCRYPT_DELETE_PASSWORD:
			hr = g_oCryptConfig.DeletePassword(pszName);
			break;

		default:
			hr = E_INVALIDARG;
	}

	return hr;
}
