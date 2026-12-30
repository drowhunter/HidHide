// SPDX-License-Identifier: MIT
// GroupNameDlg.h
#pragma once
#include "DeviceGroups.h"

// Ask for the name of a device group
class CGroupNameDlg : public CDialogEx
{
    DECLARE_DYNAMIC(CGroupNameDlg)

public:

    CGroupNameDlg() noexcept = delete;
    CGroupNameDlg(_In_ CGroupNameDlg const& rhs) = delete;
    CGroupNameDlg(_In_ CGroupNameDlg && rhs) noexcept = delete;
    CGroupNameDlg& operator=(_In_ CGroupNameDlg const& rhs) = delete;
    CGroupNameDlg& operator=(_In_ CGroupNameDlg && rhs) = delete;

    // Rename the group at the index specified, or name a new group when the index is beyond the last group
    CGroupNameDlg(_In_ HidHide::DeviceGroups const& groups, _In_ size_t index, _In_opt_ CWnd* pParent);
    virtual ~CGroupNameDlg() = default;

    // The name entered
    std::wstring const& Name() const noexcept;

private:

    // Dialog Data
#ifdef AFX_DESIGN_TIME
    enum { IDD = IDD_DIALOG_GROUP_NAME };
#endif

    void DoDataExchange(_In_ CDataExchange* pDX) override;
    BOOL OnInitDialog() override;

    // Only allow for acceptable names
    void Validate();

    DECLARE_MESSAGE_MAP()

    HidHide::DeviceGroups const m_Groups;
    size_t const                m_Index;
    std::wstring                m_Name;

    // Controls
    CEdit   m_Edit;
    CStatic m_Label;
    CButton m_Ok;
    CButton m_Cancel;

    // Events
    afx_msg void OnEnChangeName();
};
