#pragma once


/*
	shim for Windows Media Audio 2 (wpdplug.wfx)

	The plugin exports both ANSI and Unicode entry points. However
	with FsFindFirst(W)/FsFindNext(W) entry points, only the Unicode
	versions (with the W suffix) are implemented and the ANSI versions
	return error.

	Source codes ARE available (http://www.ghisler.com/plugins.htm).
*/


class CShim_MediaAudio_wfx : public CShim
{
public:

	static bool Test(CShim::CActivation *pActivation)
	{
		bool bTestOk = false;

		if (pActivation->GetType() == CShim::CActivation::ACTIVATION_FS)
		{
			bTestOk = _tcsicmp(pActivation->AsFs()->GetFsName(), TEXT("MediaAudio2")) == 0;
		}

		return bTestOk;
	}

	static CShim * Create()
	{
		return new CShim_MediaAudio_wfx();
	}

	void Activate(CShim::CActivation *pActivation)
	{
		CShim::Activate(pActivation);
		pActivation->Manager()->SetFlag(CShimManager::SHIMF_FS_FORCE_ENUMERATION_UNICODE_API);
	}

	const char * GetName() const
	{
		return "mediaaudio";
	}
};
