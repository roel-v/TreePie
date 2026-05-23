/// http://www.codeguru.com/Cpp/COM-Tech/shell/print.php/c1325/

#pragma once

#include <string>

#include <shlobj.h>

class CBrowseForFolder {
public:
    CBrowseForFolder(const HWND hParent, const LPITEMIDLIST pidl, const std::wstring& title);
    void SetOwner(const HWND hwndOwner);
    void SetRoot(const LPITEMIDLIST pidl);
    const std::wstring& GetTitle() const;
    void SetTitle(const std::wstring& title);

    UINT GetFlags() const;
    void SetFlags(const UINT ulFlags);
    const std::wstring& GetSelectedFolder() const;

    int GetImage() const;
    bool SelectFolder();
    void SetSelection(const std::wstring& path);

protected:
    virtual void OnInit() const;
    virtual void OnSelChanged(const LPITEMIDLIST pidl) const;
    void EnableOK(const bool bEnable) const;
    void SetSelection(const LPITEMIDLIST pidl) const;

    void SetStatusText(const std::wstring& text) const;

private:
    static int __stdcall BrowseCallbackProc(HWND hwnd, UINT uMsg, LPARAM lParam, LPARAM lpData);

    BROWSEINFOW m_bi;
    std::wstring title_;
    std::wstring selection_;
    std::wstring selectedFolder_;
    wchar_t m_szSelected[MAX_PATH];
    HWND m_hwnd;
};

inline UINT CBrowseForFolder::GetFlags() const
{
    return m_bi.ulFlags;
}

inline int CBrowseForFolder::GetImage() const
{
    return m_bi.iImage;
}
