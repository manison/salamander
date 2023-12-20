#pragma once

#ifndef assert
#include <assert.h>
#endif

#include <new.h>
#include <malloc.h>

struct __POSITION
{
};
typedef __POSITION* POSITION;


class CReferencedItem
{
private:
	int m_cRef;

protected:
	CReferencedItem()
	{
		m_cRef = 1;
	}
public:
	~CReferencedItem()
	{
	}

	void Reference()
	{
		++m_cRef;
	}

	void Dereference()
	{
		assert(m_cRef > 0);
		if (--m_cRef == 0) {
			delete this;
		}
	}
};


class CReferencedString : public CReferencedItem
{
protected:
	LPTSTR m_s;

public:
	CReferencedString(LPCTSTR s)
	{
		if (s)
			m_s = _tcsdup(s);
		else
			m_s = NULL;
	}

	CReferencedString(const TCHAR *s, size_t len)
	{
		if (s && len)
		{
			m_s = (char*)malloc(len + 1);
			memcpy(m_s, s, len);
			m_s[len] = '\0';
		}
		else
		{
			m_s = NULL;
		}
	}

	
	CReferencedString(const CReferencedString &copy)
	{
		// better not use
		assert(0);
		if (copy.m_s)
			m_s = _tcsdup(copy.m_s);
		else
			m_s = NULL;
	}


	~CReferencedString()
	{
		if (m_s)
			free(m_s);
	}

	LPCTSTR GetS() const
	{
		return m_s;
	}

	int Compare(const CReferencedString &s) const
	{
		return _tcscmp(m_s, s.m_s);
	}

	int Compare(LPCTSTR psz) const
	{
		return _tcscmp(m_s, psz);
	}

	bool operator == (const CReferencedString &s) const
	{
		return Compare(s) == 0;
	}

	bool operator == (LPCTSTR psz) const
	{
		return Compare(psz) == 0;
	}

	bool operator < (const CReferencedString &s) const
	{
		return Compare(s) < 0;
	}

	bool operator < (const LPCTSTR psz) const
	{
		return Compare(psz) < 0;
	}
};


class CCaseInsensitiveReferencedString : public CReferencedString
{
public:
	CCaseInsensitiveReferencedString(LPCTSTR psz) :
		CReferencedString(psz)
	{
	}

	CCaseInsensitiveReferencedString(const TCHAR *s, size_t len) :
		CReferencedString(s, len)
	{
	}

	int Compare(const CCaseInsensitiveReferencedString &s) const
	{
		return _tcscmp(m_s, s.m_s);
	}
	
	int Compare(LPCTSTR psz) const
	{
		return _tcsicmp(m_s, psz);
	}

	int Compare(const TCHAR *ps, size_t len)
	{
		int cmp = _tcsnicmp(m_s, ps, len);
		if (cmp == 0)
		{
			cmp = (int)_tcslen(m_s) - (int)len;
		}

		return cmp;
	}

	bool operator == (const CCaseInsensitiveReferencedString &s) const
	{
		return Compare(s) == 0;
	}

	bool operator == (LPCTSTR psz) const
	{
		return Compare(psz) == 0;
	}

	bool operator < (const CCaseInsensitiveReferencedString &s) const
	{
		return Compare(s) < 0;
	}

	bool operator < (const LPCTSTR psz) const
	{
		return Compare(psz) < 0;
	}
};


class CReferencedStringPair : public CReferencedItem
{
private:
	LPTSTR m_s1;
	LPTSTR m_s2;

	CReferencedStringPair(const CReferencedStringPair &copy)
	{
		assert(0);
	}
public:
	CReferencedStringPair(LPCTSTR s1, LPCTSTR s2)
	{
		if (s1)
			m_s1 = _tcsdup(s1);
		else
			m_s1 = NULL;

		if (s2)
			m_s2 = _tcsdup(s2);
		else
			m_s2 = NULL;
	}

	~CReferencedStringPair()
	{
		if (m_s1)
			free(m_s1);
		if (m_s2)
			free(m_s2);
	}

	LPCTSTR GetS1() const
	{
		return m_s1;
	}

	LPCTSTR GetS2() const
	{
		return m_s2;
	}
};


template <class T>
class ListT
{
private:
	class CNode;
	
	class CNodeBase :
		public __POSITION
	{
	public:
		CNodeBase()
		{
		}
		
		~CNodeBase()
		{
		}

	public:
		CNode *m_pNext;
		CNode *m_pPrev;

	private:
		CNodeBase(const CNodeBase&);
	};

	class CNode :
		public CNodeBase
	{
	public:
		CNode(const T& element) :
			m_element(element)
		{
		}
	
	public:
		T m_element;

	private:
		CNode(const CNode &);
	};

	CNodeBase m_head;
	size_t m_nElements;

	// Private to prevent use
	ListT(const ListT&);
	ListT& operator=(const ListT&);

	void FreeNode(CNode* pNode)
	{
		pNode->~CNode();
		free(pNode);
		assert(m_nElements > 0);
		m_nElements--;
	}

	CNode* NewNode(const T &element, CNode* pPrev, CNode* pNext)
	{
		CNode* pNewNode = (CNode*)malloc(sizeof(CNode));

		::new(pNewNode) CNode(element);

		pNewNode->m_pPrev = pPrev;
		pNewNode->m_pNext = pNext;
		m_nElements++;
		assert(m_nElements > 0);

		return pNewNode;
	}

public:
	ListT() :
		m_nElements(0)
	{
		m_head.m_pNext = (CNode*)&m_head;
		m_head.m_pPrev = (CNode*)&m_head;
	}

	~ListT()
	{
		clear();
		assert(m_nElements == 0);
	}

	bool empty() const
	{
		return (m_nElements == 0);
	}

	size_t size() const
	{
		return m_nElements;
	}

	const T& front() const
	{
		assert(!empty());
		return m_head.m_pNext->m_element;
	}

	void clear()
	{
		while (!empty())
		{
			pop_front();
		}
	}

	void pop_front()
	{
		erase(begin());
	}

	void push_back(const T &element)
	{
		CNode *pNode;
		CNode *pExPrev;
		CNode *pExHead;

		pExHead = (CNode*)&m_head;
		pExPrev = pExHead->m_pPrev;

		pNode = NewNode(element, pExPrev, pExHead);

		pExPrev->m_pNext = pNode;
		pExHead->m_pPrev = pNode;
	}

	POSITION begin() const
	{
		return m_head.m_pNext;
	}

	POSITION end() const
	{
		return (POSITION)&m_head;
	}

	POSITION next(POSITION pos) const
	{
		assert(pos);
		assert(pos != end());
		
		return ((CNode*)pos)->m_pNext;
	}

	POSITION prev(POSITION pos) const
	{
		assert(pos);
		
		return ((CNode*)pos)->m_pPrev;
	}

	const T& at(POSITION pos) const
	{
		assert(pos);
		assert(pos != end());

		return ((CNode*)pos)->m_element;
	}

	T& at(POSITION pos)
	{
		assert(pos);
		assert(pos != end());

		return ((CNode*)pos)->m_element;
	}

	POSITION insert(POSITION where, const T& val)
	{
		assert(where);
		
		if (where == end())
		{
			push_back(val);
			return begin();
		}
		else
		{
			CNode *pNode = (CNode*)where;
			CNode *pNewNode;
			
			pNewNode = NewNode(val, pNode->m_pPrev, pNode);
			pNode->m_pPrev->m_pNext = pNewNode;
			pNode->m_pPrev = pNewNode;
			
			return pNewNode;
		}
	}

	POSITION insert_sorted(const T& val)
	{
		POSITION pos = begin();

		while (pos != end() && val < at(pos))
		{
			pos = next(pos);
		}

		return insert(pos, val);
	}

	template<class Pred>
	POSITION insert_sorted(const T& val, Pred less)
	{
		POSITION pos = begin();

		while (pos != end() && less(val, at(pos)))
		{
			pos = next(pos);
		}

		return insert(pos, val);		
	}

	// for sorted lists only
	POSITION find(const T& val)
	{
		POSITION pos = begin();

		while (pos != end() && val < at(pos))
		{
			pos = next(pos);
		}

		if (pos != end() && at(pos) != val)
		{
			pos = end();
		}

		return pos;
	}

	POSITION erase(POSITION pos)
	{
		assert(pos);
		assert(pos != end());

		CNode *pExNext;
		CNode *pExPrev;
		CNode *pWhere = (CNode*)pos;

		pExNext = pWhere->m_pNext;
		pExPrev = pWhere->m_pPrev;
		pExPrev->m_pNext = pExNext;
		pExNext->m_pPrev = pExPrev;
		
		FreeNode(pWhere);
		
		return pExNext;
	}
};


template <class T>
class TreeT
{
private:
	class CLeaf;
	
	class CLeafBase : public __POSITION
	{
	public:
		CLeafBase()
		{
		}
		
		~CLeafBase()
		{
		}
		
	public:
		CLeaf *m_pChild;
		CLeaf *m_pParent;
		CLeaf *m_pSibling;
	
	private:
		CLeafBase(const CLeafBase &);
	};

	class CLeaf : public CLeafBase
	{
	public:
		CLeaf(const T& element) :
			m_element(element)
		{
		}
	
	public:
		T m_element;

	private:
		CLeaf(const CLeaf &);
	};

	CLeaf *m_pRoot;

	// Private to prevent use
	TreeT(const TreeT&);
	TreeT& operator=(const TreeT&);

	void Dispose(CLeaf *pLeaf)
	{
		if (!pLeaf)
			return;
		
		if (pLeaf->m_pChild)
		{
			Dispose(pLeaf->m_pChild);
			pLeaf->m_pChild = NULL;
		}

		CLeaf *pTmp;
		
		while (pLeaf)
		{
			pTmp = pLeaf->m_pSibling;
			FreeLeaf(pLeaf);
			pLeaf = pTmp;
		}
	}

	void FreeLeaf(CLeaf *pLeaf)
	{		
		CLeaf *pSibling = pLeaf->m_pSibling;
		if (pLeaf == m_pRoot)
		{
			m_pRoot = pSibling;
		}
		pLeaf->~CLeaf();
		free(pLeaf);
	}

	CLeaf* NewLeaf(const T &element)
	{
		CLeaf* pNewLeaf = (CLeaf*)malloc(sizeof(CLeaf));

		::new(pNewLeaf) CLeaf(element);

		pNewLeaf->m_pChild = NULL;
		pNewLeaf->m_pSibling = NULL;
		return pNewLeaf;
	}

public:
	TreeT()
	{
		m_pRoot = NULL;
	}

	~TreeT()
	{
		clear();
	}


	POSITION root() const
	{
		return m_pRoot;
	}

	POSITION child(POSITION pos) const
	{
		assert(pos);
		return ((CLeaf*)pos)->m_pChild;
	}

	POSITION parent(POSITION pos) const
	{
		assert(pos);
		return ((CLeaf*)pos)->m_pParent;
	}

	POSITION sibling(POSITION pos) const
	{
		assert(pos);
		return ((CLeaf*)pos)->m_pSibling;
	}

	void clear()
	{
		Dispose(m_pRoot);
	}

	POSITION insert(POSITION parent, const T &val)
	{
		CLeaf *pNewLeaf;
		CLeaf *pParent;
		CLeaf *pIterator;
		CLeaf *pIteratorPrev = NULL;
		CLeaf *pFirstChild;
		CLeaf *pTmp;

		pParent = (CLeaf*)parent;
		pNewLeaf = NewLeaf(val);
		pNewLeaf->m_pParent = pParent;
		pFirstChild = pParent ? pParent->m_pChild : m_pRoot;

		pIterator = pFirstChild;
		while (pIterator && pIterator->m_element < val)
		{
			pIteratorPrev = pIterator;
			pIterator = pIterator->m_pSibling;
		}

		if (pIteratorPrev)
		{
			pNewLeaf->m_pSibling = pIteratorPrev->m_pSibling;
			pIteratorPrev->m_pSibling = pNewLeaf;
		}
		else
		{
			if (pParent)
			{
				pNewLeaf->m_pSibling = pParent->m_pChild;
				pParent->m_pChild = pNewLeaf;
			}
			else
			{
				pTmp = m_pRoot;
				m_pRoot = pNewLeaf;
				pNewLeaf->m_pSibling = pTmp;
			}
		}
		
		return pNewLeaf;
	}

	const T& at(POSITION pos) const
	{
		assert(pos);
		return ((CLeaf*)pos)->m_element;
	}

	T& at(POSITION pos)
	{
		assert(pos);
		return ((CLeaf*)pos)->m_element;
	}
};
