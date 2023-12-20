#ifndef _SHIM_H
#define _SHIM_H

#pragma once


class CShim
{
public:
	class CModuleActivation;
	class CFsActivation;
	
	class CActivation
	{
	public:
		enum TYPE
		{
			ACTIVATION_NONE,
			ACTIVATION_MODULE,
			ACTIVATION_FS,
		};

	protected:
		TYPE m_type;
		class CShimManager *m_pShimMgr;

	public:		
		CActivation(class CShimManager *pShimMgr, TYPE type)
		{
			assert(pShimMgr != NULL);
			m_pShimMgr = pShimMgr;
			
			assert(type != ACTIVATION_NONE);
			m_type = type;
		}

		virtual ~CActivation()
		{
		}
		
		TYPE GetType() const
		{
			return m_type;
		}

		CShimManager * Manager()
		{
			return m_pShimMgr;
		}
		
		CModuleActivation * AsModule()
		{
			assert(m_type == ACTIVATION_MODULE);
			return static_cast<CModuleActivation *>(this);
		}

		CFsActivation * AsFs()
		{
			assert(m_type == ACTIVATION_FS);
			return static_cast<CFsActivation *>(this);
		}
	};
	
	class CModuleActivation : public CActivation
	{
	public:
		enum EXE_PACKER
		{
			EXE_PACKER_NOT_DETECTED_YET,
			EXE_PACKER_NOT_PACKED,
			EXE_PACKER_UPX,
			EXE_PACKER_HEURISTICS
		};
	
	private:
		HMODULE m_hModule;
		TCHAR m_szModName[MAX_PATH];
		const TCHAR *m_pszFileNamePart;
		IMAGE_NT_HEADERS32 *m_pNtHeaders;
		EXE_PACKER m_packer;

		CModuleActivation(const CModuleActivation &);

	public:
		CModuleActivation(class CShimManager *pShimMgr, HMODULE hModule) :
			CActivation(pShimMgr, CActivation::ACTIVATION_MODULE)
		{
			m_hModule = hModule;
			GetModuleFileName(hModule, m_szModName, MAX_PATH);
			m_pszFileNamePart = PathFindFileName(m_szModName);
			m_pNtHeaders = NULL;
			m_packer = EXE_PACKER_NOT_DETECTED_YET;
		}

		PCTSTR GetModuleName() const
		{
			return m_pszFileNamePart;
		}

		HMODULE GetModuleHandle() const
		{
			return m_hModule;
		}

		static bool IsModuleNameEqual(
			__in_z PCTSTR pszFirstModuleName,
			__in_z PCTSTR pszOtherModuleName);


		bool IsModuleNameEqual(__in_z PCTSTR pszOtherModuleName) const
		{
			return IsModuleNameEqual(m_pszFileNamePart, pszOtherModuleName);
		}
	};

	class CFsActivation : public CActivation
	{
	private:
		char m_szFsName[128];
	public:
		CFsActivation(class CShimManager *pShimMgr, const char *pszFsName) :
			CActivation(pShimMgr, CActivation::ACTIVATION_FS)
		{
			StringCbCopyA(m_szFsName, sizeof(m_szFsName), pszFsName);
		}

		const char * GetFsName() const
		{
			return m_szFsName;
		}
	};

protected:
	CShim()
	{
		m_pNext = NULL;
		m_pActivation = NULL;
	}

public:
	virtual ~CShim()
	{
		delete m_pActivation;
	}

	virtual void Activate(CActivation *pActivation)
	{
		assert(m_pActivation == NULL);
		m_pActivation = pActivation;
	}

	virtual const char * GetName() const = 0;

protected:
	CShim *m_pNext;
	friend class CShimManager;
	CActivation *m_pActivation;

private:
	CShim(const CShim &);
};


class CModuleShim : public CShim
{
public:
	static bool IsBorlandImage(HMODULE hModule);
	static bool IsCompressedImage(HMODULE hModule);
	static bool IsUPXedImage(HMODULE hModule);

	static bool HookIat(
		HMODULE hModule,
		const char *pszDllName,
		const char *pszSymbol,
		void *proc,
		void *replaces);
};


class CWindowShim : public CShim
{

};


class CShimManager
{
private:
	typedef bool (* PFN_SHIM_TEST_PROC)(CShim::CActivation *pActivation);
	typedef CShim * (* PFN_SHIM_FACTORY_PROC)(void);
	struct SHIM_REGISTRATION
	{
		PFN_SHIM_TEST_PROC Test;
		PFN_SHIM_FACTORY_PROC Create;
	};

#define SHIM_REGISTER(clsname)	{ clsname::Test, clsname::Create },
#define SHIM_LAST()		{ NULL, NULL }

	static const SHIM_REGISTRATION s_aRegistrations[];

	UINT m_uActivatedShims; // bitmask of already activated shims (bitmask indices according to the s_aRegistrations)

	CShim *m_pShimList;

	LONG m_nDisableDirCache;

	UINT m_uShimFlags;

	bool TestAndActivateShim(CShim::CActivation *pActivation);
	
	void ActivateShim(CShim *pShim, CShim::CActivation *pActivation);

public:
	enum SHIM_FLAG
	{
		/// For file system plugin force using Unicode entry points
		/// (FsFindFirstW/FsFindNextW).
		SHIMF_FS_FORCE_ENUMERATION_UNICODE_API = 0,

		/// Force using FsInitW instead of FsInit.
		SHIMF_FS_FORCE_INIT_UNICODE_API = 1,

		/// Force using FsExtractCustomIconW instead of FsExtractCustomIcon.
		SHIMF_FS_FORCE_EXTRACTICON_UNICODE_API = 2,

		/// Force using FsExecuteFileW instead of FsExecuteFile.
		SHIMF_FS_FORCE_EXEC_UNICODE_API = 3,

		/// Force using FsGetFileW instead of FsGetFile.
		SHIMF_FS_FORCE_GETFILE_UNICODE_API = 4,

		/// Force using FsPutFileW instead of FsPutFile.
		SHIMF_FS_FORCE_PUTFILE_UNICODE_API = 5,

		/// Force using FsDeleteFileW instead of FsDeleteFile.
		SHIMF_FS_FORCE_DELETEFILE_UNICODE_API = 6,

		/// Force using FsStatusInfoW instead of FsStatusInfo.
		SHIMF_FS_FORCE_STATUSINFO_UNICODE_API = 7,

		/// Force using FsMkDirW instead of FsMkDir.
		SHIMF_FS_FORCE_MKDIR_UNICODE_API = 8,

		/// Force using FsRemoveDirW instead of FsRemoveDir.
		SHIMF_FS_FORCE_REMOVEDIR_UNICODE_API = 9,

		// If adding more Unicode flags, modify PreferUnicodeApi method.

		/// This must always be the last entry.
		/// \remarks If this value is 32 or larger, you must fix
		///          the Get/SetFlag methods.
		_SHIMF_MAX
	};

	CShimManager();
	~CShimManager();

	// Activation events.
	void ModuleLoaded(HMODULE hModule);
	void ModuleUnloading(HMODULE hModule);
	void ModuleUnloaded(HMODULE hModule);
	void FsInitialized(const char *pszFsName);

	bool IsShimActive(const char *pszName) const;

	bool IsDirCacheDisabled() const 
	{
		return (m_nDisableDirCache > 0);
	}

	void DisableDirCache()
	{
		++m_nDisableDirCache;
	}

	void EnableDirCache()
	{
		assert(m_nDisableDirCache > 0);
		--m_nDisableDirCache;
	}

	void SetFlag(SHIM_FLAG flag)
	{
		m_uShimFlags |= 1 << flag;
	}

	bool GetFlag(SHIM_FLAG flag) const
	{
		return (m_uShimFlags & (1 << flag)) != 0;
	}

	void PreferUnicodeApi()
	{
		m_uShimFlags |=
			(1 << SHIMF_FS_FORCE_ENUMERATION_UNICODE_API) |
			(1 << SHIMF_FS_FORCE_INIT_UNICODE_API) |
			(1 << SHIMF_FS_FORCE_EXTRACTICON_UNICODE_API) |
			(1 << SHIMF_FS_FORCE_EXEC_UNICODE_API) |
			(1 << SHIMF_FS_FORCE_GETFILE_UNICODE_API) |
			(1 << SHIMF_FS_FORCE_PUTFILE_UNICODE_API) |
			(1 << SHIMF_FS_FORCE_DELETEFILE_UNICODE_API) |
			(1 << SHIMF_FS_FORCE_STATUSINFO_UNICODE_API) |
			(1 << SHIMF_FS_FORCE_MKDIR_UNICODE_API) |
			(1 << SHIMF_FS_FORCE_REMOVEDIR_UNICODE_API);
	}
};


#endif /* _SHIM_H */
