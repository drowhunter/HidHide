// SPDX-License-Identifier: MIT
// GroupTabCtrl.h
#pragma once

// A tab control where the number of tabs and their labels may change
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

    // Add a tab, or change the label of a tab
    void InsertTab(_In_ int index, _In_ std::wstring const& label);
    void RenameTab(_In_ int index, _In_ std::wstring const& label);

    // Get the index of the tab at the screen coordinates (or -1 when there is none)
    int TabFromScreenPoint(_In_ CPoint point) const;
};
