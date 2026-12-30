// (c) Eric Korff de Gidts
// SPDX-License-Identifier: MIT
// HidHideClientDlg.h
#pragma once
#include "IDropTarget.h"
#include "BlacklistDlg.h"
#include "WhitelistDlg.h"
#include "DeviceGroups.h"
#include "GroupTabCtrl.h"

class CHidHideClientDlg : public CDialogEx, public HidHide::IDropTarget
{
public:

    CHidHideClientDlg() noexcept = delete;
    CHidHideClientDlg(_In_ CHidHideClientDlg const& rhs) = delete;
    CHidHideClientDlg(_In_ CHidHideClientDlg&& rhs) noexcept = delete;
    CHidHideClientDlg& operator=(_In_ CHidHideClientDlg const& rhs) = delete;
    CHidHideClientDlg& operator=(_In_ CHidHideClientDlg&& rhs) = delete;

    explicit CHidHideClientDlg(_In_opt_ CWnd* pParent);
    virtual ~CHidHideClientDlg() = default;

    // Allow child dialogs access to the shared filter driver proxy
    HidHide::FilterDriverProxy& FilterDriverProxy() noexcept;

    // The device groups
    HidHide::DeviceGroups const& Groups() const noexcept;

    // Ask for a name and create a new group, optionally with a first device in it
    void CreateGroup(_In_opt_ HidHide::DevicePaths const* device);

    // Ask for a new name for the group
    void RenameGroup(_In_ size_t groupIndex);

    // Ask for confirmation and delete the group; devices that are in other groups follow these, and all others stay as they are
    void DeleteGroup(_In_ size_t groupIndex);

    // Add the device to the group or remove it
    void SetGroupMembership(_In_ size_t groupIndex, _In_ HidHide::DevicePaths const& device, _In_ bool member);

    // Let the group hide or show all of its devices
    void SetGroupHidden(_In_ size_t groupIndex, _In_ bool hidden);

    // Let the group hide the parts listed for each of the devices, and show their other parts
    void SetGroupSelection(_In_ size_t groupIndex, _In_ std::vector<std::pair<HidHide::DevicePaths, std::set<std::wstring>>> const& selection);

    // Update the groups after a device is hidden or shown by other means
    void ReconcileGroups();

    // Let the group tabs reflect the group names and what they hide
    void UpdateGroupTabs();

    // Highlight the tab at the screen coordinates when a device can be dropped on it; returns false when it can't
    bool HighlightDropTab(_In_ CPoint point);
    void ClearDropTab();

    // Add the device to the group whose tab is at the screen coordinates, or to a new group when dropped on the plus tab
    void DropDevice(_In_ HidHide::DevicePaths const& device, _In_ CPoint point);

private:

    // Handler for drop target events
    class CDropTarget : public COleDropTarget
    {
    public:

        CDropTarget(_In_ CDropTarget const& rhs) = delete;
        CDropTarget(_In_ CDropTarget&& rhs) noexcept = delete;
        CDropTarget& operator=(_In_ CDropTarget const& rhs) = delete;
        CDropTarget& operator=(_In_ CDropTarget&& rhs) = delete;

        CDropTarget() noexcept : m_IDropTarget{} {};
        virtual ~CDropTarget() {};

        // Called when the cursor first enters the window
        DROPEFFECT OnDragEnter(_In_ CWnd* pWnd, _In_ COleDataObject* pDataObject, _In_ DWORD dwKeyState, _In_ CPoint point) override
        {
            return ((nullptr == m_IDropTarget) ? DROPEFFECT_NONE : m_IDropTarget->OnDragEnter(pWnd, pDataObject, dwKeyState, point));
        }

        // Called repeatedly when the cursor is dragged over the window
        DROPEFFECT OnDragOver(_In_ CWnd* pWnd, _In_ COleDataObject* pDataObject, _In_ DWORD dwKeyState, _In_ CPoint point) override
        {
            return ((nullptr == m_IDropTarget) ? DROPEFFECT_NONE : m_IDropTarget->OnDragOver(pWnd, pDataObject, dwKeyState, point));
        }

        // Called when data is dropped into the window, initial handler
        DROPEFFECT OnDropEx(_In_ CWnd* pWnd, _In_ COleDataObject* pDataObject, _In_ DROPEFFECT dropDefault, _In_ DROPEFFECT dropList, _In_ CPoint point) override
        {
            return ((nullptr == m_IDropTarget) ? DROPEFFECT_NONE : m_IDropTarget->OnDropEx(pWnd, pDataObject, dropDefault, dropList, point));
        }

        // Define redirection
        void SetRedirectionTarget(IDropTarget& iDropTarget)
        {
            m_IDropTarget = &iDropTarget;
        }

    private:
        IDropTarget* m_IDropTarget;
    };

    // Dialog Data
#ifdef AFX_DESIGN_TIME
    enum { IDD = IDD_DIALOG_APPLICATION };
#endif

    // Tab indexes; the groups are followed by the plus tab
    static constexpr int TabApplications{ 0 };
    static constexpr int TabDevices     { 1 };
    static constexpr int TabFirstGroup  { 2 };
    int TabPlus() const noexcept;

    // Save the groups, and hide the devices that aren't shown by any of their groups
    void ApplyGroups();

    // Is it a tab on which a device can be dropped?
    bool IsDropTab(_In_ int tabIndex) const noexcept;

    // Select the tab and show its content
    void SelectTab(_In_ int tabIndex);

    // User Messages for a click on a check-box and for a click on the plus tab
    LRESULT OnUserMessageTabCheckBoxClicked(_In_ WPARAM wParam, _In_ LPARAM lParam);
    LRESULT OnUserMessageCreateGroup(_In_ WPARAM wParam, _In_ LPARAM lParam);

    // Update visibility of tab dialogs based on the currently selected tab
    void ResyncTabDialogVisibilityState();

    void DoDataExchange(_In_ CDataExchange* pDX) override;
    BOOL OnInitDialog() override;

    DECLARE_MESSAGE_MAP()

    // Acquire exclusive access to the filter driver
    std::unique_ptr<HidHide::FilterDriverProxy> m_FilterDriverProxy;

    // The device groups, and the tab shown
    HidHide::DeviceGroups m_DeviceGroups;
    int                   m_CurrentTab;

    // Drop file support
    CDropTarget m_DropTarget;

    // Controls
    HICON         m_hIcon;
    CGroupTabCtrl m_TabApplication;
    CBlacklistDlg m_BlacklistDlg;
    CWhitelistDlg m_WhitelistDlg;

    // Events
    afx_msg void OnPaint();
    afx_msg HCURSOR OnQueryDragIcon();
    afx_msg void OnTcnSelchangeTabApplication(_In_ NMHDR* pNMHDR, _Out_ LRESULT* pResult);
    afx_msg void OnShowWindow(_In_ BOOL bShow, _In_ UINT nStatus);
};
