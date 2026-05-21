/// http://www.codeguru.com/Cpp/COM-Tech/shell/print.php/c1325/

#include "OpenfileBox.h"

#include "Utf8.h"

CBrowseForFolder::CBrowseForFolder(const HWND hParent, const LPITEMIDLIST pidl, const std::string& title)
    : m_bi(), m_hwnd(NULL)
{
    m_szSelected[0] = L'\0';
    SetOwner(hParent);
    SetRoot(pidl);
    SetTitle(title);
    m_bi.lpfn = BrowseCallbackProc;
    m_bi.lParam = reinterpret_cast<LPARAM>(this);
    m_bi.pszDisplayName = m_szSelected;
}

void CBrowseForFolder::SetOwner(const HWND hwndOwner)
{
    if (m_hwnd != NULL) {
        return;
    }

    m_bi.hwndOwner = hwndOwner;
}

void CBrowseForFolder::SetRoot(const LPITEMIDLIST pidl)
{
    if (m_hwnd != NULL) {
        return;
    }

    m_bi.pidlRoot = pidl;
}

const std::wstring& CBrowseForFolder::GetTitle() const
{
    return title_;
}

void CBrowseForFolder::SetTitle(const std::string& title)
{
    if (m_hwnd != NULL) {
        return;
    }
    title_ = U2W(title);
    m_bi.lpszTitle = title_.c_str();
}

void CBrowseForFolder::SetFlags(const UINT ulFlags)
{
    if (m_hwnd != NULL) {
        return;
    }

    m_bi.ulFlags = ulFlags;
}

const std::string& CBrowseForFolder::GetSelectedFolder() const
{
    return selectedFolder_;
}

bool CBrowseForFolder::SelectFolder()
{
    bool bRet = false;

    LPITEMIDLIST pidl;
    if ((pidl = ::SHBrowseForFolderW(&m_bi)) != NULL) {

        if (SUCCEEDED(::SHGetPathFromIDListW(pidl, m_szSelected))) {
            bRet = true;
            selectedFolder_ = W2U(m_szSelected);
        }

        LPMALLOC pMalloc;
        // Retrieve a pointer to the shell's IMalloc interface
        if (SUCCEEDED(SHGetMalloc(&pMalloc))) {
            // free the PIDL that SHBrowseForFolder returned to us.
            pMalloc->Free(pidl);
            // release the shell's IMalloc interface
            (void)pMalloc->Release();
        }
    }
    m_hwnd = NULL;

    return bRet;
}

void CBrowseForFolder::OnInit() const
{
}

void CBrowseForFolder::OnSelChanged(const LPITEMIDLIST pidl) const
{
    (void)pidl;
}

void CBrowseForFolder::EnableOK(const bool bEnable) const
{
    if (m_hwnd == NULL) {
        return;
    }

    SendMessage(m_hwnd, BFFM_ENABLEOK, static_cast<WPARAM>(bEnable), NULL);
}

void CBrowseForFolder::SetSelection(const LPITEMIDLIST pidl) const
{
    if (m_hwnd == NULL) {
        return;
    }

    SendMessage(m_hwnd, BFFM_SETSELECTION, FALSE, reinterpret_cast<LPARAM>(pidl));
}

void CBrowseForFolder::SetSelection(const std::string& path)
{
    if (m_hwnd == NULL) {
        selection_ = U2W(path);
        return;
    }

    selection_ = U2W(path);
    SendMessageW(m_hwnd, BFFM_SETSELECTION, TRUE, reinterpret_cast<LPARAM>(selection_.c_str()));
}

void CBrowseForFolder::SetStatusText(const std::string& text) const
{
    if (m_hwnd == NULL) {
        return;
    }

    const std::wstring textWide = U2W(text);
    SendMessageW(m_hwnd, BFFM_SETSTATUSTEXT, NULL, reinterpret_cast<LPARAM>(textWide.c_str()));
}

int __stdcall CBrowseForFolder::BrowseCallbackProc(HWND hwnd, UINT uMsg, LPARAM lParam, LPARAM lpData)
{
    CBrowseForFolder* pbff = reinterpret_cast<CBrowseForFolder*>(lpData);
    pbff->m_hwnd = hwnd;
    if (uMsg == BFFM_INITIALIZED) {
        pbff->OnInit();
    } else if (uMsg == BFFM_SELCHANGED) {
        pbff->OnSelChanged((struct _ITEMIDLIST* const)lParam);
    }

    return 0;
}
