#pragma once


class CDynamicStringList
{
private:
	TCHAR *m_pList;
	size_t m_cchLen; ///< Length of the list, not including the 2nd terminating zero.
	size_t m_cchAlloc;

	/// \return Returns number of free characters, not including the space
	///         needed for the 2nd terminating zero.
	size_t GetFreeChars() const
	{
		return m_cchAlloc - m_cchLen;
	}

public:
	CDynamicStringList();
	~CDynamicStringList();

	PTSTR GetList()
	{
		assert(m_pList != NULL);
		return m_pList;
	}

	bool Append(PCTSTR s);
};
