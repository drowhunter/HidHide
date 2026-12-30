// SPDX-License-Identifier: MIT
// GroupTabCtrl.h
#pragma once

// Fill the image list with small icons from the resources
void CreateIconImages(_In_ std::vector<int> const& iconIds, _Inout_ CImageList& imageList);

// A tab control where the number of tabs and their labels may change, and where a group has an eye that tells if it is hidden
class CGroupTabCtrl : public CTabCtrl
{
    DECLARE_DYNAMIC(CGroupTabCtrl)

public:

    CGroupTabCtrl() noexcept = default;
    CGroupTabCtrl(_In_ CGroupTabCtrl const& rhs) = delete;
    CGroupTabCtrl(_In_ CGroupTabCtrl && rhs) noexcept = delete;
    CGroupTabCtrl& operator=(_In_ CGroupTabCtrl const& rhs) = delete;
    CGroupTabCtrl& operator=(_In_ CGroupTabCtrl && rhs) = delete;
    virtual ~CGroupTabCtrl() = default;

    // Prepare the icons; to be called once, before adding tabs
    void CreateIcons();

    // Add a tab without an icon
    void InsertPlainTab(_In_ int index, _In_ std::wstring const& label);

    // Add or update the tab of a group
    void InsertGroupTab(_In_ int index, _In_ std::wstring const& label);
    void UpdateGroupTab(_In_ int index, _In_ std::wstring const& label, _In_ bool hidden);

    // Get the index of the tab at the screen coordinates (or -1 when there is none)
    int TabFromScreenPoint(_In_ CPoint point) const;

private:

    CImageList m_Icons;
};
