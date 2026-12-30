// (c) Eric Korff de Gidts
// SPDX-License-Identifier: MIT
// BlacklistDlg.cpp
#include "stdafx.h"
#include "BlacklistDlg.h"
#include "HidHideClientDlg.h"
#include "Utils.h"
#include "Logging.h"

#include <uxtheme.h>
#include <vsstyle.h>
#pragma comment(lib, "UxTheme.lib")

// Define user-message for processing device interface arrivals
constexpr auto WM_USER_CM_NOTIFICATION_REFRESH{ WM_USER + 1 };

// The actual bit pattern for checking the check-boxes
constexpr auto LVIS_STATE_CHECKBOX_MASK      { 0x3000 };
constexpr auto LVIS_STATE_CHECKBOX_UNCHECKED { 0x1000 };
constexpr auto LVIS_STATE_CHECKBOX_CHECKED   { 0x2000 };

// The icon for a certain state
enum class ICON_EYE
{
    BLANK,
    OPEN,  // Visible
    CLOSED // Hidden, or at least a part of it
};

// A device comes with multiple interfaces so await the last notification before refreshing
constexpr UINT_PTR RefreshTimerId{ 1 };
constexpr UINT     RefreshDelay{ 500 };

namespace
{
    // The kind of check-box images available
    enum class CHECKBOX_IMAGE
    {
        NONE,
        UNCHECKED,
        CHECKED,
        UNCHECKED_DISABLED,
        CHECKED_DISABLED
    };

    constexpr auto CheckBoxSize{ 16 };

    // Draw a check-box using the current theme (if any)
    void DrawCheckBox(_In_ CDC& dc, _In_ HTHEME theme, _In_ CRect rect, _In_ CHECKBOX_IMAGE image)
    {
        auto themeState{ CBS_UNCHECKEDNORMAL };
        UINT classicState{ DFCS_BUTTONCHECK };
        switch (image)
        {
        case CHECKBOX_IMAGE::CHECKED:            themeState = CBS_CHECKEDNORMAL;     classicState = (DFCS_BUTTONCHECK | DFCS_CHECKED);                 break;
        case CHECKBOX_IMAGE::UNCHECKED_DISABLED: themeState = CBS_UNCHECKEDDISABLED; classicState = (DFCS_BUTTONCHECK | DFCS_INACTIVE);                break;
        case CHECKBOX_IMAGE::CHECKED_DISABLED:   themeState = CBS_CHECKEDDISABLED;   classicState = (DFCS_BUTTONCHECK | DFCS_CHECKED | DFCS_INACTIVE); break;
        case CHECKBOX_IMAGE::NONE: return;
        }

        if (nullptr == theme)
        {
            rect.DeflateRect(1, 1);
            dc.DrawFrameControl(rect, DFC_BUTTON, classicState);
            return;
        }

        // Center the check-box as it is slightly smaller than the image
        SIZE size{ rect.Width(), rect.Height() };
        ::GetThemePartSize(theme, dc.GetSafeHdc(), BP_CHECKBOX, themeState, nullptr, TS_TRUE, &size);
        size.cx = (std::min)(size.cx, static_cast<LONG>(rect.Width()));
        size.cy = (std::min)(size.cy, static_cast<LONG>(rect.Height()));
        CRect const target(CPoint(rect.left + ((rect.Width() - size.cx) / 2), rect.top + ((rect.Height() - size.cy) / 2)), size);
        ::DrawThemeBackground(theme, dc.GetSafeHdc(), BP_CHECKBOX, themeState, target, nullptr);
    }

    // Fill the image list with check-boxes that match the current theme
    void CreateCheckBoxImages(_In_ HWND hWnd, _In_ std::vector<CHECKBOX_IMAGE> const& images, _Inout_ CImageList& imageList)
    {
        TRACE_ALWAYS(L"");
        auto const count{ static_cast<int>(images.size()) };

        // Draw all images side by side on a bitmap with an alpha channel
        BITMAPINFO bitmapInfo{};
        bitmapInfo.bmiHeader.biSize        = sizeof(bitmapInfo.bmiHeader);
        bitmapInfo.bmiHeader.biWidth       = (count * CheckBoxSize);
        bitmapInfo.bmiHeader.biHeight      = -CheckBoxSize;
        bitmapInfo.bmiHeader.biPlanes      = 1;
        bitmapInfo.bmiHeader.biBitCount    = 32;
        bitmapInfo.bmiHeader.biCompression = BI_RGB;
        void* bits{};
        CBitmap bitmap;
        if (FALSE == bitmap.Attach(::CreateDIBSection(nullptr, &bitmapInfo, DIB_RGB_COLORS, &bits, nullptr, 0))) THROW_WIN32(ERROR_INVALID_PARAMETER);
        {
            CDC dc;
            if (FALSE == dc.CreateCompatibleDC(nullptr)) THROW_WIN32(ERROR_INVALID_PARAMETER);
            auto const previous{ dc.SelectObject(&bitmap) };
            auto const theme{ ::OpenThemeData(hWnd, L"BUTTON") };
            for (int index{}; (index < count); index++)
            {
                DrawCheckBox(dc, theme, CRect(CPoint(index * CheckBoxSize, 0), CSize(CheckBoxSize, CheckBoxSize)), images.at(index));
            }
            if (nullptr != theme) ::CloseThemeData(theme);
            dc.SelectObject(previous);
            ::GdiFlush();
        }

        if (FALSE == imageList.Create(CheckBoxSize, CheckBoxSize, ILC_COLOR32, count, 0)) THROW_WIN32(ERROR_INVALID_PARAMETER);
        if (-1 == imageList.Add(&bitmap, static_cast<CBitmap*>(nullptr))) THROW_WIN32(ERROR_INVALID_PARAMETER);
    }

    DWORD CALLBACK OnCmNotificationCallbackStatic(_In_ HCMNOTIFICATION cmNotification, _In_ PVOID context, _In_ CM_NOTIFY_ACTION cmNotifyAction, _In_ PCM_NOTIFY_EVENT_DATA cmNotifyEventData, _In_ DWORD cmNotifyEventDataSize)
    {
        TRACE_ALWAYS(L"");
        return (static_cast<CBlacklistDlg*>(context)->OnCmNotificationCallback(cmNotification, cmNotifyAction, cmNotifyEventData, cmNotifyEventDataSize));
    }

    // Get the device instance paths that matter for hiding the device
    HidHide::DevicePaths DevicePathsFromEntry(_In_ HidHide::FriendlyNamesAndHidDeviceInformation::mapped_type const& entry)
    {
        HidHide::DevicePaths result;
        for (auto const& child : entry)
        {
            result.children.emplace(child.deviceInstancePath);
            if (!child.xusbDeviceInstancePath.empty()) result.xusb.emplace(child.xusbDeviceInstancePath);
        }

        // Blocking the base container device is only valid when (a) there is a base container and (b) all of its child devices are human interface devices and (c) the filter driver is installed on its stack
        // Note that the class guid will be GUID_NULL when this is a stand-alone device
        if (!entry.empty())
        {
            auto const& first{ entry.front() };
            result.baseContainer            = first.baseContainerDeviceInstancePath;
            result.baseContainerCanBeHidden = (((GUID_DEVCLASS_HIDCLASS == first.baseContainerClassGuid) || (GUID_DEVCLASS_XUSBCLASS == first.baseContainerClassGuid)) && (entry.size() == first.baseContainerDeviceCount));
        }
        return (result);
    }

    // A menu treats an ampersand as a prefix character and a tab as a column separator
    std::wstring MenuLabel(_In_ std::wstring const& label)
    {
        std::wstring result;
        for (auto const value : label) result.append((L'&' == value) ? 2 : 1, (L'\t' == value) ? L' ' : value);
        return (result);
    }

    // Add an item to the menu
    void AppendMenuItem(_In_ CMenu& menu, _In_ UINT flags, _In_ UINT_PTR id, _In_ std::wstring const& label)
    {
        if (FALSE == menu.AppendMenuW((MF_STRING | flags), id, label.c_str())) THROW_WIN32(ERROR_INVALID_PARAMETER);
    }

    // Get the location for a menu that belongs to a button
    CPoint MenuLocation(_In_ CWnd const& button)
    {
        CRect rect;
        button.GetWindowRect(&rect);
        return (CPoint(rect.left, rect.bottom));
    }
}

IMPLEMENT_DYNAMIC(CBlacklistDlg, CDialogEx)

#pragma warning(push)
#pragma warning(disable: 26454 28213) // Warnings caused by Microsoft MFC macros
BEGIN_MESSAGE_MAP(CBlacklistDlg, CDialogEx)
    ON_NOTIFY(TVN_ITEMCHANGING, IDC_TREE_BLACKLIST, &CBlacklistDlg::OnTvnItemChangingTreeBlacklist)
    ON_NOTIFY(TVN_ITEMCHANGED, IDC_TREE_BLACKLIST, &CBlacklistDlg::OnTvnItemChangedTreeBlacklist)
    ON_BN_CLICKED(IDC_CHECK_BLACKLIST_FILTER,      &CBlacklistDlg::OnBnClickedCheckFilter)
    ON_BN_CLICKED(IDC_CHECK_BLACKLIST_GAMING,      &CBlacklistDlg::OnBnClickedCheckGaming)
    ON_BN_CLICKED(IDC_CHECK_BLACKLIST_ENABLE,      &CBlacklistDlg::OnBnClickedCheckEnable)
    ON_MESSAGE(WM_USER_CM_NOTIFICATION_REFRESH,    &CBlacklistDlg::OnUserMessageRefresh)
    ON_NOTIFY(TVN_SELCHANGED, IDC_TREE_BLACKLIST,  &CBlacklistDlg::OnTvnSelChangedTreeBlacklist)
    ON_NOTIFY(TVN_BEGINDRAG, IDC_TREE_BLACKLIST,   &CBlacklistDlg::OnTvnBeginDragTreeBlacklist)
    ON_BN_CLICKED(IDC_BUTTON_BLACKLIST_GROUPS,     &CBlacklistDlg::OnBnClickedButtonGroups)
    ON_BN_CLICKED(IDC_RADIO_GROUP_HIDE,            &CBlacklistDlg::OnBnClickedRadioGroupHide)
    ON_BN_CLICKED(IDC_RADIO_GROUP_SHOW,            &CBlacklistDlg::OnBnClickedRadioGroupShow)
    ON_BN_CLICKED(IDC_BUTTON_GROUP_ADD,            &CBlacklistDlg::OnBnClickedButtonGroupAdd)
    ON_BN_CLICKED(IDC_BUTTON_GROUP_REMOVE,         &CBlacklistDlg::OnBnClickedButtonGroupRemove)
    ON_BN_CLICKED(IDC_BUTTON_GROUP_RENAME,         &CBlacklistDlg::OnBnClickedButtonGroupRename)
    ON_BN_CLICKED(IDC_BUTTON_GROUP_DELETE,         &CBlacklistDlg::OnBnClickedButtonGroupDelete)
    ON_NOTIFY(NM_CUSTOMDRAW, IDC_TREE_BLACKLIST,   &CBlacklistDlg::OnNMCustomDrawTreeBlacklist)
    ON_WM_TIMER()
    ON_WM_CONTEXTMENU()
    ON_WM_MOUSEMOVE()
    ON_WM_LBUTTONUP()
    ON_WM_CAPTURECHANGED()
    ON_WM_SHOWWINDOW()
END_MESSAGE_MAP()
#pragma warning(pop)

_Use_decl_annotations_
LRESULT CGroupRadioButton::WindowProc(UINT message, WPARAM wParam, LPARAM lParam)
{
    if (WM_SETFOCUS != message) return (CButton::WindowProc(message, wParam, lParam));
    m_ReceivingFocus = true;
    auto const result{ CButton::WindowProc(message, wParam, lParam) };
    m_ReceivingFocus = false;
    return (result);
}

_Use_decl_annotations_
CBlacklistDlg::CBlacklistDlg(CHidHideClientDlg& hidHideClientDlg, CWnd* pParent)
    : CDialogEx(IDD_DIALOG_BLACKLIST, pParent)
    , HidHide::IDropTarget()
    , m_HidHideClientDlg{ hidHideClientDlg }
    , m_BlacklistItemData{}
    , m_GroupIndex{ AllDevices }
    , m_DraggedDevice{}
    , m_UpdatingCheckBoxes{ false }
    , m_FilterOnTop{ true }
    , m_Blacklist{}
    , m_CmNotificationHandle{}
    , m_ImageList{}
    , m_CheckBoxes{}
    , m_ReadOnlyCheckBoxes{}
    , m_Filter{}
    , m_Gaming{}
    , m_Enable{}
    , m_Guidance{}
    , m_Groups{}
    , m_GroupHide{}
    , m_GroupShow{}
    , m_GroupAdd{}
    , m_GroupRemove{}
    , m_GroupRename{}
    , m_GroupDelete{}
{
    TRACE_ALWAYS(L"");
}

CBlacklistDlg::~CBlacklistDlg()
{
    TRACE_ALWAYS(L"");

    // Unsubscribe from HID device arrival
    ::CM_Unregister_Notification(m_CmNotificationHandle);
}

HidHide::FilterDriverProxy& CBlacklistDlg::FilterDriverProxy() noexcept
{
    return (m_HidHideClientDlg.FilterDriverProxy());
}

_Use_decl_annotations_
DWORD CBlacklistDlg::OnCmNotificationCallback(HCMNOTIFICATION cmNotification, CM_NOTIFY_ACTION cmNotifyAction, PCM_NOTIFY_EVENT_DATA cmNotifyEventData, DWORD cmNotifyEventDataSize)
{
    UNREFERENCED_PARAMETER(cmNotification);
    UNREFERENCED_PARAMETER(cmNotifyEventData);
    UNREFERENCED_PARAMETER(cmNotifyEventDataSize);

    // Only act when devices are connected or disconnected
    // Note that this is called from another thread while the timer has to be started by the thread owning the window
    if ((CM_NOTIFY_ACTION_DEVICEINTERFACEARRIVAL == cmNotifyAction) || (CM_NOTIFY_ACTION_DEVICEINTERFACEREMOVAL == cmNotifyAction))
    {
        TRACE_ALWAYS(L"");
        PostMessageW(WM_USER_CM_NOTIFICATION_REFRESH, TRUE, NULL);
    }

    return (0);
}

_Use_decl_annotations_
void CBlacklistDlg::DoDataExchange(CDataExchange* pDX)
{
    TRACE_ALWAYS(L"");
    CDialogEx::DoDataExchange(pDX);
    DDX_Control(pDX, IDC_TREE_BLACKLIST,            m_Blacklist);
    DDX_Control(pDX, IDC_CHECK_BLACKLIST_FILTER,    m_Filter);
    DDX_Control(pDX, IDC_CHECK_BLACKLIST_GAMING,    m_Gaming);
    DDX_Control(pDX, IDC_CHECK_BLACKLIST_ENABLE,    m_Enable);
    DDX_Control(pDX, IDC_STATIC_BLACKLIST_GUIDANCE, m_Guidance);
    DDX_Control(pDX, IDC_BUTTON_BLACKLIST_GROUPS,   m_Groups);
    DDX_Control(pDX, IDC_RADIO_GROUP_HIDE,          m_GroupHide);
    DDX_Control(pDX, IDC_RADIO_GROUP_SHOW,          m_GroupShow);
    DDX_Control(pDX, IDC_BUTTON_GROUP_ADD,          m_GroupAdd);
    DDX_Control(pDX, IDC_BUTTON_GROUP_REMOVE,       m_GroupRemove);
    DDX_Control(pDX, IDC_BUTTON_GROUP_RENAME,       m_GroupRename);
    DDX_Control(pDX, IDC_BUTTON_GROUP_DELETE,       m_GroupDelete);
}

BOOL CBlacklistDlg::OnInitDialog()
{
    TRACE_ALWAYS(L"");
    CDialogEx::OnInitDialog();

    // Apply the labels from the string table
    m_Filter.SetWindowTextW  (HidHide::StringTable(IDS_CHECK_BLACKLIST_FILTER).c_str());
    m_Gaming.SetWindowTextW  (HidHide::StringTable(IDS_CHECK_BLACKLIST_GAMING).c_str());
    m_Enable.SetWindowTextW  (HidHide::StringTable(IDS_CHECK_BLACKLIST_ENABLE).c_str());
    m_Groups.SetWindowTextW     (HidHide::StringTable(IDS_BUTTON_BLACKLIST_GROUPS).c_str());
    m_GroupHide.SetWindowTextW  (HidHide::StringTable(IDS_RADIO_GROUP_HIDE).c_str());
    m_GroupShow.SetWindowTextW  (HidHide::StringTable(IDS_RADIO_GROUP_SHOW).c_str());
    m_GroupAdd.SetWindowTextW   (HidHide::StringTable(IDS_BUTTON_GROUP_ADD).c_str());
    m_GroupRemove.SetWindowTextW(HidHide::StringTable(IDS_BUTTON_GROUP_REMOVE).c_str());
    m_GroupRename.SetWindowTextW(HidHide::StringTable(IDS_BUTTON_GROUP_RENAME).c_str());
    m_GroupDelete.SetWindowTextW(HidHide::StringTable(IDS_BUTTON_GROUP_DELETE).c_str());

    // Reflect the current Active state in the check-box
    m_Filter.SetCheck(BST_CHECKED);
    m_Gaming.SetCheck(BST_CHECKED);
    m_Enable.SetCheck(FilterDriverProxy().GetActive() ? BST_CHECKED : BST_UNCHECKED);

    // Prepare list icons
    if (FALSE == m_ImageList.Create(16, 16, (ILC_COLOR32 | ILC_MASK), 3, 1)) THROW_WIN32(ERROR_INVALID_PARAMETER);
    for (auto const iconId : { IDI_ICON_BLACKLIST_EYE_BLANK, IDI_ICON_BLACKLIST_EYE_OPEN, IDI_ICON_BLACKLIST_EYE_CLOSED })
    {
        auto const icon{ static_cast<HICON>(::LoadImageW(AfxGetApp()->m_hInstance, MAKEINTRESOURCEW(iconId), IMAGE_ICON, 16, 16, LR_DEFAULTCOLOR)) };
        if (nullptr == icon) THROW_WIN32_LAST_ERROR;
        auto const index{ m_ImageList.Add(icon) };
        ::DestroyIcon(icon);
        if (-1 == index) THROW_WIN32(ERROR_INVALID_PARAMETER);
    }
    m_Blacklist.SetImageList(&m_ImageList, TVSIL_NORMAL);

    // The images are indexed by check-box state, where the first one isn't used
    CreateCheckBoxImages(m_Blacklist.GetSafeHwnd(), { CHECKBOX_IMAGE::NONE, CHECKBOX_IMAGE::UNCHECKED, CHECKBOX_IMAGE::CHECKED }, m_CheckBoxes);
    CreateCheckBoxImages(m_Blacklist.GetSafeHwnd(), { CHECKBOX_IMAGE::NONE, CHECKBOX_IMAGE::UNCHECKED_DISABLED, CHECKBOX_IMAGE::CHECKED_DISABLED }, m_ReadOnlyCheckBoxes);

    UpdateControls();

    // All set ... now subscribe to HID device arrival ... as this may trigger window messages too
    CM_NOTIFY_FILTER cmNotifyFilter{ sizeof(CM_NOTIFY_FILTER), CM_NOTIFY_FILTER_FLAG_ALL_INTERFACE_CLASSES, CM_NOTIFY_FILTER_TYPE_DEVICEINTERFACE, 0, 0 };
    if (auto const result{ ::CM_Register_Notification(&cmNotifyFilter, this, &OnCmNotificationCallbackStatic, &m_CmNotificationHandle) }; (CR_SUCCESS != result)) THROW_CONFIGRET(result);

    return (TRUE);
}

_Use_decl_annotations_
void CBlacklistDlg::OnShowWindow(BOOL bShow, UINT nStatus)
{
    TRACE_ALWAYS(L"");
    CDialogEx::OnShowWindow(bShow, nStatus);
    if (FALSE != bShow) Refresh();
}

void CBlacklistDlg::Refresh()
{
    TRACE_ALWAYS(L"");
    PostMessageW(WM_USER_CM_NOTIFICATION_REFRESH, 0, NULL);
}

_Use_decl_annotations_
LRESULT CBlacklistDlg::OnUserMessageRefresh(WPARAM wParam, LPARAM lParam)
{
    TRACE_ALWAYS(L"");
    UNREFERENCED_PARAMETER(lParam);

    // Restart the timer when the refresh is to be delayed
    if (0 != wParam)
    {
        SetTimer(RefreshTimerId, RefreshDelay, nullptr);
        return (0);
    }

    // As the strings are referenced be sure to delete the list entries first
    if (FALSE == m_Blacklist.DeleteAllItems()) THROW_WIN32(ERROR_INVALID_PARAMETER);

    // Get the human interface devices and their associated model information
    m_BlacklistItemData = { HidHide::HidDevices(false) };

    // Devices may have been hidden or shown by another application
    m_HidHideClientDlg.ReconcileGroups();
    FillTree();
    if (FALSE != IsWindowVisible()) m_Blacklist.SetFocus();

    return (0);
}

void CBlacklistDlg::FillTree()
{
    TRACE_ALWAYS(L"");

    m_Blacklist.UpdateData(FALSE);
    if (FALSE == m_Blacklist.DeleteAllItems()) THROW_WIN32(ERROR_INVALID_PARAMETER);

    // The check-boxes are read-only for a group
    if (auto const checkBoxes{ (AllDevices == m_GroupIndex) ? &m_CheckBoxes : &m_ReadOnlyCheckBoxes }; (checkBoxes->GetSafeHandle() != TreeView_GetImageList(m_Blacklist.GetSafeHwnd(), TVSIL_STATE))) TreeView_SetImageList(m_Blacklist.GetSafeHwnd(), checkBoxes->GetSafeHandle(), TVSIL_STATE);

    // Get the black-listed devices
    auto const deviceInstancePathsBlacklisted{ FilterDriverProxy().GetBlacklist() };

    // Fill the tree
    for (auto const& topLevelEntry : m_BlacklistItemData)
    {
        auto const devicePaths{ DevicePathsFromEntry(topLevelEntry.second) };
        auto const hiddenState{ HidHide::DeviceHiddenState(devicePaths, deviceInstancePathsBlacklisted) };
        auto const topLevelEntryBlacklisted{ HidHide::HiddenState::ALL == hiddenState };
        auto const anyChildEntryBlacklisted{ HidHide::HiddenState::NONE != hiddenState };

        // The filter for gaming devices doesn't apply to a group
        if (AllDevices != m_GroupIndex)
        {
            if (!HidHide::GroupContainsDevice(m_HidHideClientDlg.Groups().at(m_GroupIndex), devicePaths)) continue;
            if (FilteredAsDisconnected(topLevelEntry.second)) continue;
        }
        else if (!PassesFilters(topLevelEntry.second, hiddenState))
        {
            continue;
        }

        // The check-boxes of a group are about what the group wants, while the icon tells if the device is actually hidden
        auto const group{ (AllDevices == m_GroupIndex) ? nullptr : &m_HidHideClientDlg.Groups().at(m_GroupIndex) };
        auto const topLevelChecked{ (nullptr == group) ? topLevelEntryBlacklisted : (HidHide::HiddenState::ALL == HidHide::GroupDeviceHiddenState(*group, devicePaths)) };

        // Add the top-level entry
        TVINSERTSTRUCTW tvInsert;
        tvInsert.item.mask             = (TVIF_IMAGE | TVIF_SELECTEDIMAGE | TVIF_TEXT | TVIF_STATE);
        tvInsert.hParent               = nullptr;
        tvInsert.hInsertAfter          = TVI_LAST;
        tvInsert.itemex.state          = (topLevelChecked ? LVIS_STATE_CHECKBOX_CHECKED : LVIS_STATE_CHECKBOX_UNCHECKED);
        tvInsert.itemex.state         |= (std::any_of(std::begin(topLevelEntry.second), std::end(topLevelEntry.second), [](HidHide::HidDeviceInformation const& value) { return (value.present); }) ? TVIS_BOLD : 0);
        tvInsert.itemex.stateMask      = (TVIS_USERMASK | TVIS_BOLD);
        tvInsert.itemex.iImage         = static_cast<int>(anyChildEntryBlacklisted ? ICON_EYE::CLOSED : ICON_EYE::OPEN);
        tvInsert.itemex.iSelectedImage = static_cast<int>(anyChildEntryBlacklisted ? ICON_EYE::CLOSED : ICON_EYE::OPEN);
        tvInsert.item.pszText          = const_cast<LPWSTR>(topLevelEntry.first.c_str());
        auto const hParent{ m_Blacklist.InsertItem(&tvInsert) };
        if (nullptr == hParent) THROW_WIN32(ERROR_INVALID_PARAMETER);

        // Add its children
        for (auto const& child : topLevelEntry.second)
        {
            auto const childEntryBlacklisted{ (std::end(deviceInstancePathsBlacklisted) != std::find(std::begin(deviceInstancePathsBlacklisted), std::end(deviceInstancePathsBlacklisted), child.deviceInstancePath)) };
            auto const childChecked{ (nullptr == group) ? (topLevelEntryBlacklisted || childEntryBlacklisted) : (0 != group->hiddenPaths.count(child.deviceInstancePath)) };
            tvInsert.hParent               = hParent;
            tvInsert.itemex.state          = (childChecked ? LVIS_STATE_CHECKBOX_CHECKED : LVIS_STATE_CHECKBOX_UNCHECKED);
            tvInsert.itemex.state         |= (child.present ? TVIS_BOLD : 0);
            tvInsert.itemex.stateMask      = (TVIS_USERMASK | TVIS_BOLD);
            tvInsert.itemex.iImage         = static_cast<int>(ICON_EYE::BLANK);
            tvInsert.itemex.iSelectedImage = static_cast<int>(ICON_EYE::BLANK);
            tvInsert.item.pszText = const_cast<LPWSTR>(child.usage.c_str());
            auto const hItem{ m_Blacklist.InsertItem(&tvInsert) };
            if (nullptr == hItem) THROW_WIN32(ERROR_INVALID_PARAMETER);
            if (FALSE == m_Blacklist.SetItemData(hItem, reinterpret_cast<DWORD_PTR>(&child))) THROW_WIN32(ERROR_INVALID_PARAMETER);
        }
    }

    m_Blacklist.SortChildren(TVI_ROOT);
    m_Blacklist.SelectItem(m_Blacklist.GetFirstVisibleItem());
    m_Blacklist.UpdateData(TRUE);

    UpdateControls();
}

bool CBlacklistDlg::PassesFilters(HidHide::FriendlyNamesAndHidDeviceInformation::mapped_type const& entry, HidHide::HiddenState state) const
{
    // Skip the entry when present-only is selected and the device isn't present
    if (FilteredAsDisconnected(entry)) return (false);

    // Always show the entry when it is black-listed as the gaming device classification isn't reliable
    if (HidHide::HiddenState::NONE != state) return (true);

    // Skip the entry when gaming-only is selected and its not a gaming device
    if ((0 != (m_Gaming.GetCheck() & BST_CHECKED)) && (std::none_of(std::begin(entry), std::end(entry), [](HidHide::HidDeviceInformation const& value) { return (value.gamingDevice); }))) return (false);

    return (true);
}

bool CBlacklistDlg::FilteredAsDisconnected(HidHide::FriendlyNamesAndHidDeviceInformation::mapped_type const& entry) const
{
    return ((0 != (m_Filter.GetCheck() & BST_CHECKED)) && (std::none_of(std::begin(entry), std::end(entry), [](HidHide::HidDeviceInformation const& value) { return (value.present); })));
}

void CBlacklistDlg::UpdateControls()
{
    TRACE_ALWAYS(L"");
    auto const allDevices{ AllDevices == m_GroupIndex };

    // The first two check-boxes trade places as a group starts with the options for hiding and showing it
    if (allDevices != m_FilterOnTop)
    {
        CRect filterRect;
        CRect gamingRect;
        m_Filter.GetWindowRect(&filterRect);
        m_Gaming.GetWindowRect(&gamingRect);
        ScreenToClient(&filterRect);
        ScreenToClient(&gamingRect);
        m_Filter.MoveWindow(gamingRect);
        m_Gaming.MoveWindow(filterRect);
        m_FilterOnTop = allDevices;
    }

    m_Gaming.ShowWindow(allDevices ? SW_SHOWNA : SW_HIDE);
    m_Groups.ShowWindow(allDevices ? SW_SHOWNA : SW_HIDE);
    for (auto const control : std::initializer_list<CButton*>{ &m_GroupHide, &m_GroupShow, &m_GroupAdd, &m_GroupRemove, &m_GroupRename, &m_GroupDelete }) control->ShowWindow(allDevices ? SW_HIDE : SW_SHOWNA);

    // Avoid flicker by only updating the guidance on changes
    auto const guidance{ HidHide::StringTable(allDevices ? IDS_STATIC_BLACKLIST_GUIDANCE : IDS_STATIC_GROUP_GUIDANCE) };
    CString currentGuidance;
    m_Guidance.GetWindowTextW(currentGuidance);
    if (guidance != currentGuidance.GetString()) m_Guidance.SetWindowTextW(guidance.c_str());

    auto const deviceSelected{ nullptr != m_Blacklist.GetSelectedItem() };
    m_Groups.EnableWindow(deviceSelected);
    m_GroupRemove.EnableWindow(deviceSelected);

    if (!allDevices)
    {
        auto const [state, anyDevice] { GroupState(m_HidHideClientDlg.Groups().at(m_GroupIndex)) };

        // Neither one is selected while the group hides some of its devices and shows the others
        m_GroupHide.SetCheck((anyDevice && (HidHide::HiddenState::ALL  == state)) ? BST_CHECKED : BST_UNCHECKED);
        m_GroupShow.SetCheck((anyDevice && (HidHide::HiddenState::NONE == state)) ? BST_CHECKED : BST_UNCHECKED);
        m_GroupHide.EnableWindow(anyDevice);
        m_GroupShow.EnableWindow(anyDevice);
    }
}

_Use_decl_annotations_
void CBlacklistDlg::ShowGroup(size_t groupIndex)
{
    TRACE_ALWAYS(L"");
    m_GroupIndex = groupIndex;
    FillTree();
}

std::vector<HidHide::DevicePaths> CBlacklistDlg::Devices() const
{
    std::vector<HidHide::DevicePaths> result;
    for (auto const& entry : m_BlacklistItemData) result.emplace_back(DevicePathsFromEntry(entry.second));
    return (result);
}

_Use_decl_annotations_
std::pair<HidHide::HiddenState, bool> CBlacklistDlg::GroupState(HidHide::DeviceGroup const& group) const
{
    auto const devices{ Devices() };
    auto const anyDevice{ std::any_of(std::begin(devices), std::end(devices), [&group](HidHide::DevicePaths const& device) { return (HidHide::GroupContainsDevice(group, device)); }) };
    return (std::make_pair(HidHide::GroupHiddenState(group, devices), anyDevice));
}

_Use_decl_annotations_
void CBlacklistDlg::SetGroupHidden(bool hidden)
{
    TRACE_ALWAYS(L"");
    if (AllDevices == m_GroupIndex) return;
    m_HidHideClientDlg.SetGroupHidden(m_GroupIndex, hidden);
    FillTree();
}

std::optional<HidHide::DevicePaths> CBlacklistDlg::DeviceFromTreeItem(HTREEITEM hItem) const
{
    if (nullptr == hItem) return (std::nullopt);
    auto const hParent{ m_Blacklist.GetParentItem(hItem) };
    auto const hChild{ m_Blacklist.GetChildItem((nullptr == hParent) ? hItem : hParent) };
    if (nullptr == hChild) return (std::nullopt);
    auto const child{ reinterpret_cast<HidHide::HidDeviceInformation const*>(m_Blacklist.GetItemData(hChild)) };

    // The tree items reference the elements of the entry they belong to
    for (auto const& entry : m_BlacklistItemData)
    {
        if (std::any_of(std::begin(entry.second), std::end(entry.second), [child](HidHide::HidDeviceInformation const& value) { return (&value == child); })) return (DevicePathsFromEntry(entry.second));
    }
    return (std::nullopt);
}

_Use_decl_annotations_
void CBlacklistDlg::OnTvnItemChangingTreeBlacklist(NMHDR* pNMHDR, LRESULT* pResult)
{
    TRACE_PERFORMANCE(L"");

    // Individual devices can only be hidden or shown on the devices tab, so reject changes of a check-box when showing a group
    auto const& change{ *reinterpret_cast<NMTVITEMCHANGE*>(pNMHDR) };
    auto const checkBoxOld{ (LVIS_STATE_CHECKBOX_MASK & change.uStateOld) };
    auto const checkBoxNew{ (LVIS_STATE_CHECKBOX_MASK & change.uStateNew) };
    *pResult = (((AllDevices != m_GroupIndex) && (0 != checkBoxOld) && (0 != checkBoxNew) && (checkBoxOld != checkBoxNew)) ? TRUE : FALSE);
}

_Use_decl_annotations_
void CBlacklistDlg::OnTvnItemChangedTreeBlacklist(NMHDR* pNMHDR, LRESULT* pResult)
{
    TRACE_ALWAYS(L"");
    *pResult = 0;
    auto const& pNMTVItemChange{ *reinterpret_cast<NMTVITEMCHANGE*>(pNMHDR) };

    // Filter-out any event that doesn't relate to changes
    auto const checkBoxOld{ (LVIS_STATE_CHECKBOX_MASK & pNMTVItemChange.uStateOld) };
    auto const checkBoxNew{ (LVIS_STATE_CHECKBOX_MASK & pNMTVItemChange.uStateNew) };
    if ((m_UpdatingCheckBoxes) || (checkBoxOld == checkBoxNew) || (0 == checkBoxOld) || (0 == checkBoxNew)) return;
    auto const checked { (LVIS_STATE_CHECKBOX_CHECKED == (LVIS_STATE_CHECKBOX_MASK & pNMTVItemChange.uStateNew)) };
    auto const hParent { m_Blacklist.GetParentItem(pNMTVItemChange.hItem) };
    auto const topLevel{ (nullptr == hParent) };

    if (topLevel)
    {
        // A top-level change is also applied to all of its children
        for (auto hChild{ m_Blacklist.GetChildItem(pNMTVItemChange.hItem) }; (nullptr != hChild); hChild = m_Blacklist.GetNextSiblingItem(hChild)) SetTreeItemChecked(hChild, checked);
    }
    else
    {
        // The top-level is checked only when all of its children are
        auto allChecked{ true };
        for (auto hChild{ m_Blacklist.GetChildItem(hParent) }; (nullptr != hChild); hChild = m_Blacklist.GetNextSiblingItem(hChild)) allChecked = (allChecked && TreeItemChecked(hChild));
        SetTreeItemChecked(hParent, allChecked);
    }

    ProcessSelection();
    UpdateTreeIcons();
    UpdateControls();
}

void CBlacklistDlg::SetTreeItemChecked(HTREEITEM hItem, bool checked)
{
    if (checked == TreeItemChecked(hItem)) return;
    m_UpdatingCheckBoxes = true;
    auto const result{ m_Blacklist.SetItemState(hItem, (checked ? LVIS_STATE_CHECKBOX_CHECKED : LVIS_STATE_CHECKBOX_UNCHECKED), LVIS_STATE_CHECKBOX_MASK) };
    m_UpdatingCheckBoxes = false;
    if (FALSE == result) THROW_WIN32(ERROR_INVALID_PARAMETER);
}

bool CBlacklistDlg::TreeItemChecked(HTREEITEM hItem) const
{
    return (LVIS_STATE_CHECKBOX_CHECKED == (LVIS_STATE_CHECKBOX_MASK & m_Blacklist.GetItemState(hItem, TVIS_USERMASK)));
}

void CBlacklistDlg::UpdateTreeIcons()
{
    TRACE_ALWAYS(L"");
    auto const blacklist{ FilterDriverProxy().GetBlacklist() };
    for (auto hItem{ m_Blacklist.GetRootItem() }; (nullptr != hItem); hItem = m_Blacklist.GetNextItem(hItem, TVGN_NEXT))
    {
        auto const device{ DeviceFromTreeItem(hItem) };
        if (!device) continue;
        auto const image{ static_cast<int>((HidHide::HiddenState::NONE == HidHide::DeviceHiddenState(*device, blacklist)) ? ICON_EYE::OPEN : ICON_EYE::CLOSED) };
        int current{};
        int currentSelected{};
        if ((FALSE != m_Blacklist.GetItemImage(hItem, current, currentSelected)) && (image == current)) continue;
        if (FALSE == m_Blacklist.SetItemImage(hItem, image, image)) THROW_WIN32(ERROR_INVALID_PARAMETER);
    }
}

void CBlacklistDlg::ProcessSelection()
{
    TRACE_ALWAYS(L"");

    // Construct the new black-list for the filter driver
    // The tree may only show some of the devices so be sure to preserve the selection made for all others
    auto deviceInstancePaths{ FilterDriverProxy().GetBlacklist() };

    // Drop the entries of devices that are no longer known to the system
    std::set<std::wstring> known;
    for (auto const& device : Devices())
    {
        known.emplace(device.baseContainer);
        known.insert(std::begin(device.xusb), std::end(device.xusb));
        known.insert(std::begin(device.children), std::end(device.children));
    }
    for (auto it{ std::begin(deviceInstancePaths) }; (std::end(deviceInstancePaths) != it);) it = ((0 == known.count(*it)) ? deviceInstancePaths.erase(it) : std::next(it));

    for (auto hItem{ m_Blacklist.GetRootItem() }; (nullptr != hItem); hItem = m_Blacklist.GetNextItem(hItem, TVGN_NEXT))
    {
        auto const device{ DeviceFromTreeItem(hItem) };
        if (!device) continue;
        HidHide::ShowDevice(*device, deviceInstancePaths);

        // Hide the device as a whole, including its base container and XInput device node when applicable
        if (LVIS_STATE_CHECKBOX_CHECKED == (LVIS_STATE_CHECKBOX_MASK & m_Blacklist.GetItemState(hItem, TVIS_USERMASK)))
        {
            HidHide::HideDevice(*device, deviceInstancePaths);
            continue;
        }

        // Block the individual child devices
        for (auto hChild{ m_Blacklist.GetChildItem(hItem) }; (nullptr != hChild); hChild = m_Blacklist.GetNextSiblingItem(hChild))
        {
            if (LVIS_STATE_CHECKBOX_CHECKED == (LVIS_STATE_CHECKBOX_MASK & m_Blacklist.GetItemState(hChild, TVIS_USERMASK)))
            {
                auto const childItemData{ reinterpret_cast<HidHide::HidDeviceInformation*>(m_Blacklist.GetItemData(hChild)) };
                if (nullptr == childItemData) THROW_WIN32(ERROR_INVALID_PARAMETER);
                deviceInstancePaths.emplace(childItemData->deviceInstancePath);
                if (!childItemData->xusbDeviceInstancePath.empty())
                {
                    deviceInstancePaths.emplace(childItemData->xusbDeviceInstancePath);
                }
            }
        }
    }

    // Forward the new selection to the filter driver
    FilterDriverProxy().SetBlacklist(deviceInstancePaths);

    // A device that is hidden or shown here is hidden or shown by all of its groups
    m_HidHideClientDlg.ReconcileGroups();
}

void CBlacklistDlg::OnBnClickedCheckFilter()
{
    TRACE_ALWAYS(L"");
    Refresh();
}

void CBlacklistDlg::OnBnClickedCheckGaming()
{
    TRACE_ALWAYS(L"");
    Refresh();
}

void CBlacklistDlg::OnBnClickedCheckEnable()
{
    TRACE_ALWAYS(L"");
    FilterDriverProxy().SetActive(0 != (m_Enable.GetCheck() & BST_CHECKED));
}

_Use_decl_annotations_
void CBlacklistDlg::ShowGroupMenu(HidHide::DevicePaths const& device, CPoint point)
{
    TRACE_ALWAYS(L"");
    auto const& groups{ m_HidHideClientDlg.Groups() };

    // Menu item id zero indicates no selection was made
    CMenu menu;
    if (FALSE == menu.CreatePopupMenu()) THROW_WIN32_LAST_ERROR;
    for (size_t index{}; (index < groups.size()); index++)
    {
        AppendMenuItem(menu, (HidHide::GroupContainsDevice(groups.at(index), device) ? MF_CHECKED : MF_UNCHECKED), (index + 1), MenuLabel(groups.at(index).name));
    }
    if (!groups.empty()) menu.AppendMenuW(MF_SEPARATOR);
    AppendMenuItem(menu, MF_ENABLED, (groups.size() + 1), HidHide::StringTable(IDS_MENU_GROUP_NEW));

    auto const selected{ static_cast<size_t>(menu.TrackPopupMenu((TPM_RETURNCMD | TPM_NONOTIFY | TPM_RIGHTBUTTON), point.x, point.y, this)) };
    if (0 == selected) return;
    if (groups.size() < selected)
    {
        m_HidHideClientDlg.CreateGroup(&device);
    }
    else
    {
        m_HidHideClientDlg.SetGroupMembership((selected - 1), device, !HidHide::GroupContainsDevice(groups.at(selected - 1), device));
        FillTree();
    }
}

void CBlacklistDlg::OnBnClickedButtonGroups()
{
    TRACE_ALWAYS(L"");
    if (auto const device{ DeviceFromTreeItem(m_Blacklist.GetSelectedItem()) }; device) ShowGroupMenu(*device, MenuLocation(m_Groups));
}

void CBlacklistDlg::OnBnClickedRadioGroupHide()
{
    TRACE_ALWAYS(L"");
    if (!m_GroupHide.ReceivingFocus()) SetGroupHidden(true); else UpdateControls();
}

void CBlacklistDlg::OnBnClickedRadioGroupShow()
{
    TRACE_ALWAYS(L"");
    if (!m_GroupShow.ReceivingFocus()) SetGroupHidden(false); else UpdateControls();
}

void CBlacklistDlg::OnBnClickedButtonGroupAdd()
{
    TRACE_ALWAYS(L"");
    if (AllDevices == m_GroupIndex) return;

    // Offer the devices listed on the devices tab that aren't in the group yet
    // Be sure to use a copy as the list may be refreshed while the menu is shown
    auto const blacklist{ FilterDriverProxy().GetBlacklist() };
    std::vector<HidHide::DevicePaths> devices;
    CMenu menu;
    if (FALSE == menu.CreatePopupMenu()) THROW_WIN32_LAST_ERROR;
    for (auto const& entry : m_BlacklistItemData)
    {
        auto const device{ DevicePathsFromEntry(entry.second) };
        if (HidHide::GroupContainsDevice(m_HidHideClientDlg.Groups().at(m_GroupIndex), device)) continue;
        if (!PassesFilters(entry.second, HidHide::DeviceHiddenState(device, blacklist))) continue;
        devices.emplace_back(device);
        AppendMenuItem(menu, MF_ENABLED, devices.size(), MenuLabel(entry.first));
    }
    if (devices.empty()) AppendMenuItem(menu, MF_GRAYED, 0, HidHide::StringTable(IDS_MENU_GROUP_NO_DEVICES));

    auto const point{ MenuLocation(m_GroupAdd) };
    auto const selected{ static_cast<size_t>(menu.TrackPopupMenu((TPM_RETURNCMD | TPM_NONOTIFY | TPM_RIGHTBUTTON), point.x, point.y, this)) };
    if ((0 == selected) || (devices.size() < selected)) return;
    m_HidHideClientDlg.SetGroupMembership(m_GroupIndex, devices.at(selected - 1), true);
    FillTree();
}

void CBlacklistDlg::OnBnClickedButtonGroupRemove()
{
    TRACE_ALWAYS(L"");
    if (AllDevices == m_GroupIndex) return;
    if (auto const device{ DeviceFromTreeItem(m_Blacklist.GetSelectedItem()) }; device)
    {
        m_HidHideClientDlg.SetGroupMembership(m_GroupIndex, *device, false);
        FillTree();
    }
}

void CBlacklistDlg::OnBnClickedButtonGroupRename()
{
    TRACE_ALWAYS(L"");
    if (AllDevices != m_GroupIndex) m_HidHideClientDlg.RenameGroup(m_GroupIndex);
}

void CBlacklistDlg::OnBnClickedButtonGroupDelete()
{
    TRACE_ALWAYS(L"");
    if (AllDevices != m_GroupIndex) m_HidHideClientDlg.DeleteGroup(m_GroupIndex);
}

_Use_decl_annotations_
void CBlacklistDlg::OnTvnSelChangedTreeBlacklist(NMHDR* pNMHDR, LRESULT* pResult)
{
    TRACE_ALWAYS(L"");
    auto const deviceSelected{ nullptr != reinterpret_cast<NMTREEVIEWW*>(pNMHDR)->itemNew.hItem };
    m_Groups.EnableWindow(deviceSelected);
    m_GroupRemove.EnableWindow(deviceSelected);
    *pResult = 0;
}

_Use_decl_annotations_
void CBlacklistDlg::OnContextMenu(CWnd* pWnd, CPoint point)
{
    TRACE_ALWAYS(L"");
    if ((nullptr == pWnd) || (pWnd->GetSafeHwnd() != m_Blacklist.GetSafeHwnd()))
    {
        CDialogEx::OnContextMenu(pWnd, point);
        return;
    }

    // Use the device below the mouse pointer or, when using the keyboard, the device selected
    auto hItem{ m_Blacklist.GetSelectedItem() };
    if ((-1 == point.x) && (-1 == point.y))
    {
        CRect rect{};
        if ((nullptr == hItem) || (FALSE == m_Blacklist.GetItemRect(hItem, &rect, TRUE))) return;
        point = CPoint(rect.left, rect.bottom);
        m_Blacklist.ClientToScreen(&point);
    }
    else
    {
        auto location{ point };
        m_Blacklist.ScreenToClient(&location);
        hItem = m_Blacklist.HitTest(location);
        if (nullptr == hItem) return;
        m_Blacklist.SelectItem(hItem);
    }
    if (auto const device{ DeviceFromTreeItem(hItem) }; device) ShowGroupMenu(*device, point);
}

_Use_decl_annotations_
void CBlacklistDlg::OnTvnBeginDragTreeBlacklist(NMHDR* pNMHDR, LRESULT* pResult)
{
    TRACE_ALWAYS(L"");
    *pResult = 0;
    m_DraggedDevice = DeviceFromTreeItem(reinterpret_cast<NMTREEVIEWW*>(pNMHDR)->itemNew.hItem);
    if (m_DraggedDevice) SetCapture();
}

_Use_decl_annotations_
void CBlacklistDlg::OnMouseMove(UINT nFlags, CPoint point)
{
    TRACE_PERFORMANCE(L"");
    if (m_DraggedDevice)
    {
        ClientToScreen(&point);
        ::SetCursor(::LoadCursorW(nullptr, (m_HidHideClientDlg.HighlightDropTab(point) ? IDC_HAND : IDC_NO)));
        return;
    }
    CDialogEx::OnMouseMove(nFlags, point);
}

_Use_decl_annotations_
void CBlacklistDlg::OnLButtonUp(UINT nFlags, CPoint point)
{
    TRACE_ALWAYS(L"");
    if (m_DraggedDevice)
    {
        // Releasing the capture ends the drag operation
        auto const device{ *m_DraggedDevice };
        ClientToScreen(&point);
        ::ReleaseCapture();
        m_HidHideClientDlg.DropDevice(device, point);
        return;
    }
    CDialogEx::OnLButtonUp(nFlags, point);
}

_Use_decl_annotations_
void CBlacklistDlg::OnCaptureChanged(CWnd* pWnd)
{
    TRACE_ALWAYS(L"");
    if (m_DraggedDevice)
    {
        m_DraggedDevice.reset();
        m_HidHideClientDlg.ClearDropTab();
    }
    CDialogEx::OnCaptureChanged(pWnd);
}

void CBlacklistDlg::OnCancel()
{
    TRACE_ALWAYS(L"");

    // Escape cancels a drag operation; otherwise ignore it as the base class would hide this tab page
    if (m_DraggedDevice) ::ReleaseCapture();
}

void CBlacklistDlg::OnOK()
{
    TRACE_ALWAYS(L"");

    // Ignore the enter key as the base class would hide this tab page
}

bool CBlacklistDlg::TreeItemPresent(HTREEITEM hItem) const
{
    // Only the children have item data; a device is connected when any of its children is
    auto const isPresent{ [this](HTREEITEM hChild)
    {
        auto const child{ reinterpret_cast<HidHide::HidDeviceInformation const*>(m_Blacklist.GetItemData(hChild)) };
        return ((nullptr != child) && (child->present));
    } };
    if (nullptr != m_Blacklist.GetParentItem(hItem)) return (isPresent(hItem));
    for (auto hChild{ m_Blacklist.GetChildItem(hItem) }; (nullptr != hChild); hChild = m_Blacklist.GetNextSiblingItem(hChild))
    {
        if (isPresent(hChild)) return (true);
    }
    return (false);
}

_Use_decl_annotations_
void CBlacklistDlg::OnNMCustomDrawTreeBlacklist(NMHDR* pNMHDR, LRESULT* pResult)
{
    TRACE_PERFORMANCE(L"");
    *pResult = CDRF_DODEFAULT;
    auto& customDraw{ *reinterpret_cast<NMTVCUSTOMDRAW*>(pNMHDR) };
    if (CDDS_PREPAINT == customDraw.nmcd.dwDrawStage)
    {
        *pResult = CDRF_NOTIFYITEMDRAW;
    }
    else if (CDDS_ITEMPREPAINT == customDraw.nmcd.dwDrawStage)
    {
        // Gray-out disconnected devices, while preserving the contrast of a highlighted item
        auto const highlighted{ (0 != (CDIS_SELECTED & customDraw.nmcd.uItemState)) && (m_Blacklist.GetSafeHwnd() == ::GetFocus()) };
        if ((!highlighted) && (!TreeItemPresent(reinterpret_cast<HTREEITEM>(customDraw.nmcd.dwItemSpec)))) customDraw.clrText = ::GetSysColor(COLOR_GRAYTEXT);
    }
}

_Use_decl_annotations_
void CBlacklistDlg::OnTimer(UINT_PTR nIDEvent)
{
    TRACE_ALWAYS(L"");
    if (RefreshTimerId == nIDEvent)
    {
        KillTimer(RefreshTimerId);
        Refresh();
        return;
    }
    CDialogEx::OnTimer(nIDEvent);
}
