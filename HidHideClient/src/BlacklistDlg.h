// (c) Eric Korff de Gidts
// SPDX-License-Identifier: MIT
// BlacklistDlg.h
#pragma once
#include "IDropTarget.h"
#include "FilterDriverProxy.h"
#include "HID.h"
#include "DeviceGroups.h"

class CHidHideClientDlg;

// A radio button also reports a click when it merely receives the focus, for example when the window is activated
class CGroupRadioButton : public CButton
{
public:

    // Is the click reported caused by the button receiving the focus?
    bool ReceivingFocus() const noexcept { return (m_ReceivingFocus); }

protected:

    LRESULT WindowProc(_In_ UINT message, _In_ WPARAM wParam, _In_ LPARAM lParam) override;

private:

    bool m_ReceivingFocus{};
};

class CBlacklistDlg : public CDialogEx, public HidHide::IDropTarget
{
    DECLARE_DYNAMIC(CBlacklistDlg)

public:

    CBlacklistDlg() noexcept = delete;
    CBlacklistDlg(_In_ CBlacklistDlg const& rhs) = delete;
    CBlacklistDlg(_In_ CBlacklistDlg && rhs) noexcept = delete;
    CBlacklistDlg& operator=(_In_ CBlacklistDlg const& rhs) = delete;
    CBlacklistDlg& operator=(_In_ CBlacklistDlg && rhs) = delete;

    CBlacklistDlg(_In_ CHidHideClientDlg& hidHideClientDlg, _In_opt_ CWnd* pParent);
    virtual ~CBlacklistDlg();

    // Notification handler called when a PnP event of the specified type occurs
    // Be sure to handle Plug and Play device events as quickly as possible
    DWORD OnCmNotificationCallback(_In_ HCMNOTIFICATION cmNotification, _In_ CM_NOTIFY_ACTION cmNotifyAction, _In_reads_bytes_(cmNotifyEventDataSize) PCM_NOTIFY_EVENT_DATA cmNotifyEventData, _In_ DWORD cmNotifyEventDataSize);

    // Post a request to refresh the list
    void Refresh();

    // The value for showing all devices instead of the devices in a group
    static constexpr size_t AllDevices{ static_cast<size_t>(-1) };

    // Show the devices in the group at the index specified, or all devices
    void ShowGroup(_In_ size_t groupIndex);

    // Get all devices
    std::vector<HidHide::DevicePaths> Devices() const;

    // Determine how much of the group is hidden and if there are any devices in it
    std::pair<HidHide::HiddenState, bool> GroupState(_In_ HidHide::DeviceGroup const& group) const;

private:

    // Hide or show all devices in the group shown
    void SetGroupHidden(_In_ bool hidden);

    // Dialog Data
#ifdef AFX_DESIGN_TIME
    enum { IDD = IDD_DIALOG_BLACKLIST };
#endif

    void DoDataExchange(_In_ CDataExchange* pDX) override;
    BOOL OnInitDialog() override;

    void OnCancel() override;
    void OnOK() override;

    // User Message on CM Notification Callbacks
    LRESULT OnUserMessageRefresh(_In_ WPARAM wParam, _In_ LPARAM lParam);

    // Fill the tree using the device information already gathered
    void FillTree();

    // Show the controls that apply for all devices, or for a group
    void UpdateControls();

    // Get the device the tree item belongs to (if any)
    std::optional<HidHide::DevicePaths> DeviceFromTreeItem(HTREEITEM hItem) const;

    // Is the entry shown, considering the filter check-boxes?
    bool PassesFilters(HidHide::FriendlyNamesAndHidDeviceInformation::mapped_type const& entry, HidHide::HiddenState state) const;

    // Is the device, or the part of the device, the tree item represents currently connected?
    bool TreeItemPresent(HTREEITEM hItem) const;

    // Change the check-box of a tree item, without processing it as a change made by the user
    void SetTreeItemChecked(HTREEITEM hItem, bool checked);
    bool TreeItemChecked(HTREEITEM hItem) const;

    // Let the icons reflect which devices are actually hidden
    void UpdateTreeIcons();

    // Forward the check-boxes to the filter driver
    void ProcessSelection();

    // Is the entry left out because it is disconnected?
    bool FilteredAsDisconnected(HidHide::FriendlyNamesAndHidDeviceInformation::mapped_type const& entry) const;

    // Let the user select the groups the device belongs to
    void ShowGroupMenu(_In_ HidHide::DevicePaths const& device, _In_ CPoint point);

    // The shared filter driver proxy
    HidHide::FilterDriverProxy& FilterDriverProxy() noexcept;

    DECLARE_MESSAGE_MAP()

    // The parent
    CHidHideClientDlg& m_HidHideClientDlg;

    // The item data for the black-list
    HidHide::FriendlyNamesAndHidDeviceInformation m_BlacklistItemData;

    // The group shown, or AllDevices
    size_t m_GroupIndex;

    // The device being dragged (if any)
    std::optional<HidHide::DevicePaths> m_DraggedDevice;

    // Is a check-box being changed by the dialog itself?
    bool m_UpdatingCheckBoxes;

    // Is the filter check-box located above the one for gaming devices?
    bool m_FilterOnTop;

    // Controls
    CTreeCtrl       m_Blacklist;
    HCMNOTIFICATION m_CmNotificationHandle;
    CImageList      m_ImageList;
    CImageList      m_CheckBoxes;
    CImageList      m_ReadOnlyCheckBoxes;
    CButton         m_Filter;
    CButton         m_Gaming;
    CButton         m_Enable;
    CStatic         m_Guidance;
    CButton         m_Groups;
    CGroupRadioButton m_GroupHide;
    CGroupRadioButton m_GroupShow;
    CButton         m_GroupAdd;
    CButton         m_GroupRemove;
    CButton         m_GroupRename;
    CButton         m_GroupDelete;

    // Events
    afx_msg void OnTvnItemChangingTreeBlacklist(_In_ NMHDR* pNMHDR, _Out_ LRESULT* pResult);
    afx_msg void OnTvnItemChangedTreeBlacklist(_In_ NMHDR* pNMHDR, _Out_ LRESULT* pResult);
    afx_msg void OnBnClickedCheckFilter();
    afx_msg void OnBnClickedCheckGaming();
    afx_msg void OnBnClickedCheckEnable();
    afx_msg void OnBnClickedButtonGroups();
    afx_msg void OnBnClickedRadioGroupHide();
    afx_msg void OnBnClickedRadioGroupShow();
    afx_msg void OnBnClickedButtonGroupAdd();
    afx_msg void OnBnClickedButtonGroupRemove();
    afx_msg void OnBnClickedButtonGroupRename();
    afx_msg void OnBnClickedButtonGroupDelete();
    afx_msg void OnTvnSelChangedTreeBlacklist(_In_ NMHDR* pNMHDR, _Out_ LRESULT* pResult);
    afx_msg void OnTvnBeginDragTreeBlacklist(_In_ NMHDR* pNMHDR, _Out_ LRESULT* pResult);
    afx_msg void OnNMCustomDrawTreeBlacklist(_In_ NMHDR* pNMHDR, _Out_ LRESULT* pResult);
    afx_msg void OnTimer(_In_ UINT_PTR nIDEvent);
    afx_msg void OnContextMenu(_In_ CWnd* pWnd, _In_ CPoint point);
    afx_msg void OnMouseMove(_In_ UINT nFlags, _In_ CPoint point);
    afx_msg void OnLButtonUp(_In_ UINT nFlags, _In_ CPoint point);
    afx_msg void OnCaptureChanged(_In_ CWnd* pWnd);
    afx_msg void OnShowWindow(_In_ BOOL bShow, _In_ UINT nStatus);
};
