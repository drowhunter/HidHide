// SPDX-License-Identifier: MIT
// GroupTabCtrl.h
#pragma once
#include "DeviceGroups.h"

// Message sent to the parent when the check-box on a tab is clicked, where wParam is the tab index
constexpr UINT WM_APP_TAB_CHECKBOX_CLICKED{ WM_APP + 1 };

// The kind of check-box images available
enum class CHECKBOX_IMAGE
{
    NONE,
    UNCHECKED,
    MIXED,
    CHECKED,
    UNCHECKED_DISABLED,
    CHECKED_DISABLED
};

// Fill the image list with check-boxes that match the current theme
void CreateCheckBoxImages(_In_ HWND hWnd, _In_ std::vector<CHECKBOX_IMAGE> const& images, _Inout_ CImageList& imageList);

// A tab control where tabs may have a check-box in front of their label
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

    // Prepare the check-box images; to be called once, before adding tabs
    void CreateCheckBoxes();

    // Add a tab without a check-box
    void InsertPlainTab(_In_ int index, _In_ std::wstring const& label);

    // Add or update a tab with a check-box; the check-box is grayed-out when disabled
    void InsertCheckBoxTab(_In_ int index, _In_ std::wstring const& label);
    void UpdateCheckBoxTab(_In_ int index, _In_ std::wstring const& label, _In_ HidHide::HiddenState state, _In_ bool enabled);

    // Get the index of the tab at the screen coordinates (or -1 when there is none)
    int TabFromScreenPoint(_In_ CPoint point) const;

private:

    // Notify the parent when the check-box is clicked; returns false when the location isn't at a check-box
    bool ProcessCheckBoxClick(_In_ CPoint point);

    DECLARE_MESSAGE_MAP()

    CImageList m_CheckBoxes;

    // Events
    afx_msg void OnLButtonDown(_In_ UINT nFlags, _In_ CPoint point);
    afx_msg void OnLButtonDblClk(_In_ UINT nFlags, _In_ CPoint point);
};
