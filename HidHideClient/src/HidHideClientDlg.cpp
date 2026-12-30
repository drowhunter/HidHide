// (c) Eric Korff de Gidts
// SPDX-License-Identifier: MIT
// HidHideClientDlg.cpp
#include "stdafx.h"
#include "HidHideClient.h"
#include "HidHideClientDlg.h"
#include "FilterDriverProxy.h"
#include "DeviceGroupStorage.h"
#include "GroupNameDlg.h"
#include "Utils.h"
#include "Logging.h"

// Define user-message for creating a group once the tab control is done processing the click on the plus tab
constexpr UINT WM_APP_CREATE_GROUP{ WM_APP_TAB_CHECKBOX_CLICKED + 1 };

#pragma warning(push)
#pragma warning(disable: 26454 28213) // Warnings caused by Microsoft MFC macros
BEGIN_MESSAGE_MAP(CHidHideClientDlg, CDialogEx)
    ON_WM_PAINT()
    ON_WM_QUERYDRAGICON()
    ON_NOTIFY(TCN_SELCHANGE, IDC_TAB_APPLICATION, &CHidHideClientDlg::OnTcnSelchangeTabApplication)
    ON_MESSAGE(WM_APP_TAB_CHECKBOX_CLICKED, &CHidHideClientDlg::OnUserMessageTabCheckBoxClicked)
    ON_MESSAGE(WM_APP_CREATE_GROUP, &CHidHideClientDlg::OnUserMessageCreateGroup)
    ON_WM_SHOWWINDOW()
END_MESSAGE_MAP()
#pragma warning(pop)

_Use_decl_annotations_
CHidHideClientDlg::CHidHideClientDlg(CWnd* pParent)
    : CDialogEx(IDD_DIALOG_APPLICATION, pParent)
    , m_FilterDriverProxy{}
    , m_DeviceGroups{}
    , m_CurrentTab{ TabApplications }
    , m_DropTarget{}
    , m_hIcon{}
    , m_TabApplication{}
    , m_BlacklistDlg(*this, nullptr)
    , m_WhitelistDlg(*this, nullptr)
{
    TRACE_ALWAYS(L"");
    m_hIcon = ::AfxGetApp()->LoadIcon(IDR_DIALOG_APPLICATION);
}

HidHide::FilterDriverProxy& CHidHideClientDlg::FilterDriverProxy() noexcept
{
    return (*m_FilterDriverProxy.get());
}

_Use_decl_annotations_
void CHidHideClientDlg::DoDataExchange(CDataExchange* pDX)
{
    TRACE_ALWAYS(L"");
    CDialogEx::DoDataExchange(pDX);
    DDX_Control(pDX, IDC_TAB_APPLICATION, m_TabApplication);
}

BOOL CHidHideClientDlg::OnInitDialog()
{
    TRACE_ALWAYS(L"");
    CDialogEx::OnInitDialog();

    // Acquire exclusive access to the filter driver
    m_FilterDriverProxy = std::make_unique<HidHide::FilterDriverProxy>(true);

    // Register this window as a drop target
    m_DropTarget.Register(this);

    // Set the dialog title and include the version number, as defined via a define from the build environment
    std::wostringstream title;
    title << HidHide::StringTable(IDS_DIALOG_APPLICATION) << L" v" << _L(BldProductVersion);
    SetWindowTextW(title.str().c_str());

    // Add tabs to tab-control so the height of the client rectangle is defined
    m_DeviceGroups = HidHide::LoadDeviceGroups();
    m_TabApplication.CreateCheckBoxes();
    m_TabApplication.InsertPlainTab(TabApplications, HidHide::StringTable(IDS_TAB_APPLICATION_HEADER_0));
    m_TabApplication.InsertPlainTab(TabDevices,      HidHide::StringTable(IDS_TAB_APPLICATION_HEADER_1));
    for (size_t index{}; (index < m_DeviceGroups.size()); index++) m_TabApplication.InsertCheckBoxTab((TabFirstGroup + static_cast<int>(index)), m_DeviceGroups.at(index).name);
    m_TabApplication.InsertPlainTab(TabPlus(),       HidHide::StringTable(IDS_TAB_APPLICATION_HEADER_PLUS));

    // Determine the proper offset for the tab dialogs
    CRect clientRect;
    CRect windowRect;
    m_TabApplication.GetClientRect(&clientRect);
    m_TabApplication.AdjustRect(FALSE, &clientRect);
    m_TabApplication.GetWindowRect(&windowRect);
    ScreenToClient(windowRect);
    clientRect.OffsetRect(windowRect.left, windowRect.top);

    // Create the dialogs (invisible per default)
    m_BlacklistDlg.Create(IDD_DIALOG_BLACKLIST, m_TabApplication.GetWindow(IDD_DIALOG_BLACKLIST));
    m_BlacklistDlg.MoveWindow(clientRect);
    m_WhitelistDlg.Create(IDD_DIALOG_WHITELIST, m_TabApplication.GetWindow(IDD_DIALOG_WHITELIST));
    m_WhitelistDlg.MoveWindow(clientRect);

    // Keep the dialogs above the tab control, or it paints over them whenever a tab changes
    m_BlacklistDlg.SetWindowPos(&CWnd::wndTop, 0, 0, 0, 0, (SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE));
    m_WhitelistDlg.SetWindowPos(&CWnd::wndTop, 0, 0, 0, 0, (SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE));

    // The check-boxes on the group tabs depend on the device information
    if (!m_DeviceGroups.empty()) m_BlacklistDlg.Refresh();

    return (TRUE);
}

void CHidHideClientDlg::OnPaint()
{
    TRACE_ALWAYS(L"");
    if (IsIconic())
    {
        CPaintDC dc(this); // device context for painting

        SendMessage(WM_ICONERASEBKGND, reinterpret_cast<WPARAM>(dc.GetSafeHdc()), 0);

        // Center icon in client rectangle
        int cxIcon = GetSystemMetrics(SM_CXICON);
        int cyIcon = GetSystemMetrics(SM_CYICON);
        CRect rect;
        GetClientRect(&rect);
        int x = (rect.Width() - cxIcon + 1) / 2;
        int y = (rect.Height() - cyIcon + 1) / 2;

        // Draw the icon
        dc.DrawIcon(x, y, m_hIcon);
    }
    else
    {
        CDialogEx::OnPaint();
    }
}

HCURSOR CHidHideClientDlg::OnQueryDragIcon()
{
    TRACE_ALWAYS(L"");
    return static_cast<HCURSOR>(m_hIcon);
}

void CHidHideClientDlg::ResyncTabDialogVisibilityState()
{
    TRACE_ALWAYS(L"");
    m_CurrentTab = m_TabApplication.GetCurSel();
    if (TabApplications == m_CurrentTab)
    {
        m_BlacklistDlg.ShowWindow(SW_HIDE);
        m_WhitelistDlg.ShowWindow(SW_SHOW);
        m_DropTarget.SetRedirectionTarget(m_WhitelistDlg);
    }
    else
    {
        // The devices and the groups share the same dialog
        m_WhitelistDlg.ShowWindow(SW_HIDE);
        m_BlacklistDlg.ShowGroup((TabDevices == m_CurrentTab) ? CBlacklistDlg::AllDevices : static_cast<size_t>(m_CurrentTab - TabFirstGroup));
        m_BlacklistDlg.ShowWindow(SW_SHOW);
        m_DropTarget.SetRedirectionTarget(m_BlacklistDlg);
    }
}

_Use_decl_annotations_
void CHidHideClientDlg::OnTcnSelchangeTabApplication(NMHDR* pNMHDR, LRESULT* pResult)
{
    TRACE_ALWAYS(L"");
    UNREFERENCED_PARAMETER(pNMHDR);
    *pResult = 0;

    // The plus tab has no content so stay at the current tab while asking for a name
    if (TabPlus() == m_TabApplication.GetCurSel())
    {
        m_TabApplication.SetCurSel(m_CurrentTab);
        PostMessageW(WM_APP_CREATE_GROUP, 0, 0);
        return;
    }
    ResyncTabDialogVisibilityState();
}

_Use_decl_annotations_
void CHidHideClientDlg::OnShowWindow(BOOL bShow, UINT nStatus)
{
    TRACE_ALWAYS(L"");
    CDialogEx::OnShowWindow(bShow, nStatus);
    SelectTab(TabApplications);
}

int CHidHideClientDlg::TabPlus() const noexcept
{
    return (TabFirstGroup + static_cast<int>(m_DeviceGroups.size()));
}

_Use_decl_annotations_
bool CHidHideClientDlg::IsDropTab(int tabIndex) const noexcept
{
    return ((TabFirstGroup <= tabIndex) && (tabIndex <= TabPlus()));
}

_Use_decl_annotations_
void CHidHideClientDlg::SelectTab(int tabIndex)
{
    TRACE_ALWAYS(L"");
    m_TabApplication.SetCurSel(tabIndex);
    ResyncTabDialogVisibilityState();
}

HidHide::DeviceGroups const& CHidHideClientDlg::Groups() const noexcept
{
    return (m_DeviceGroups);
}

_Use_decl_annotations_
void CHidHideClientDlg::CreateGroup(HidHide::DevicePaths const* device)
{
    TRACE_ALWAYS(L"");
    CGroupNameDlg dlg(m_DeviceGroups, m_DeviceGroups.size(), this);
    if (IDOK != dlg.DoModal()) return;

    // The new group takes the place of the plus tab
    HidHide::DeviceGroup group{ dlg.Name(), {}, {} };
    if (nullptr != device) HidHide::AddDeviceToGroup(group, *device, FilterDriverProxy().GetBlacklist());
    auto const tabIndex{ TabPlus() };
    m_DeviceGroups.emplace_back(group);
    HidHide::SaveDeviceGroups(m_DeviceGroups);
    m_TabApplication.InsertCheckBoxTab(tabIndex, group.name);
    SelectTab(tabIndex);
}

_Use_decl_annotations_
void CHidHideClientDlg::RenameGroup(size_t groupIndex)
{
    TRACE_ALWAYS(L"");
    CGroupNameDlg dlg(m_DeviceGroups, groupIndex, this);
    if (IDOK != dlg.DoModal()) return;
    m_DeviceGroups.at(groupIndex).name = dlg.Name();
    HidHide::SaveDeviceGroups(m_DeviceGroups);
    UpdateGroupTabs();
}

_Use_decl_annotations_
void CHidHideClientDlg::DeleteGroup(size_t groupIndex)
{
    TRACE_ALWAYS(L"");
    auto const question{ m_DeviceGroups.at(groupIndex).name + L"\n\n" + HidHide::StringTable(IDS_STATIC_GROUP_DELETE) };
    if (IDYES != MessageBoxW(question.c_str(), HidHide::StringTable(IDS_DIALOG_APPLICATION).c_str(), (MB_YESNO | MB_ICONQUESTION | MB_DEFBUTTON2))) return;

    // Move away from the group before deleting it
    SelectTab(TabDevices);
    m_DeviceGroups.erase(std::begin(m_DeviceGroups) + groupIndex);
    ApplyGroups();
    if (FALSE == m_TabApplication.DeleteItem(TabFirstGroup + static_cast<int>(groupIndex))) THROW_WIN32(ERROR_INVALID_PARAMETER);
    m_BlacklistDlg.ShowGroup(CBlacklistDlg::AllDevices);
}

_Use_decl_annotations_
void CHidHideClientDlg::SetGroupMembership(size_t groupIndex, HidHide::DevicePaths const& device, bool member)
{
    TRACE_ALWAYS(L"");
    auto& group{ m_DeviceGroups.at(groupIndex) };
    if (member) HidHide::AddDeviceToGroup(group, device, FilterDriverProxy().GetBlacklist()); else HidHide::RemoveDeviceFromGroup(group, device);
    ApplyGroups();
    UpdateGroupTabs();
}

_Use_decl_annotations_
void CHidHideClientDlg::SetGroupHidden(size_t groupIndex, bool hidden)
{
    TRACE_ALWAYS(L"");
    HidHide::SetGroupHidden(m_DeviceGroups.at(groupIndex), hidden);
    ApplyGroups();
}

_Use_decl_annotations_
void CHidHideClientDlg::SetGroupSelection(size_t groupIndex, std::vector<std::pair<HidHide::DevicePaths, std::set<std::wstring>>> const& selection)
{
    TRACE_ALWAYS(L"");
    for (auto const& entry : selection) HidHide::SetGroupDeviceHidden(m_DeviceGroups.at(groupIndex), entry.first, entry.second);
    ApplyGroups();
}

void CHidHideClientDlg::ApplyGroups()
{
    TRACE_ALWAYS(L"");
    HidHide::SaveDeviceGroups(m_DeviceGroups);
    auto blacklist{ FilterDriverProxy().GetBlacklist() };
    HidHide::ApplyGroups(m_DeviceGroups, m_BlacklistDlg.Devices(), blacklist);
    FilterDriverProxy().SetBlacklist(blacklist);
}

void CHidHideClientDlg::ReconcileGroups()
{
    TRACE_ALWAYS(L"");
    if (HidHide::ReconcileGroups(m_DeviceGroups, m_BlacklistDlg.Devices(), FilterDriverProxy().GetBlacklist())) HidHide::SaveDeviceGroups(m_DeviceGroups);
}

void CHidHideClientDlg::UpdateGroupTabs()
{
    TRACE_ALWAYS(L"");
    for (size_t index{}; (index < m_DeviceGroups.size()); index++)
    {
        auto const [state, anyDevice] { m_BlacklistDlg.GroupState(m_DeviceGroups.at(index)) };
        m_TabApplication.UpdateCheckBoxTab((TabFirstGroup + static_cast<int>(index)), m_DeviceGroups.at(index).name, state, anyDevice);
    }
}

_Use_decl_annotations_
bool CHidHideClientDlg::HighlightDropTab(CPoint point)
{
    auto const tabIndex{ m_TabApplication.TabFromScreenPoint(point) };
    for (int index{ TabFirstGroup }; (index <= TabPlus()); index++) m_TabApplication.HighlightItem(index, (index == tabIndex));
    return (IsDropTab(tabIndex));
}

void CHidHideClientDlg::ClearDropTab()
{
    TRACE_ALWAYS(L"");
    for (int index{ TabFirstGroup }; (index <= TabPlus()); index++) m_TabApplication.HighlightItem(index, FALSE);
}

_Use_decl_annotations_
void CHidHideClientDlg::DropDevice(HidHide::DevicePaths const& device, CPoint point)
{
    TRACE_ALWAYS(L"");
    auto const tabIndex{ m_TabApplication.TabFromScreenPoint(point) };
    if (!IsDropTab(tabIndex)) return;
    if (TabPlus() == tabIndex)
    {
        CreateGroup(&device);
        return;
    }
    SetGroupMembership(static_cast<size_t>(tabIndex - TabFirstGroup), device, true);
}

_Use_decl_annotations_
LRESULT CHidHideClientDlg::OnUserMessageTabCheckBoxClicked(WPARAM wParam, LPARAM lParam)
{
    TRACE_ALWAYS(L"");
    UNREFERENCED_PARAMETER(lParam);
    auto const tabIndex{ static_cast<int>(wParam) };
    if ((TabFirstGroup <= tabIndex) && (tabIndex < TabPlus())) m_BlacklistDlg.ToggleGroup(static_cast<size_t>(tabIndex - TabFirstGroup));
    return (0);
}

_Use_decl_annotations_
LRESULT CHidHideClientDlg::OnUserMessageCreateGroup(WPARAM wParam, LPARAM lParam)
{
    TRACE_ALWAYS(L"");
    UNREFERENCED_PARAMETER(wParam);
    UNREFERENCED_PARAMETER(lParam);
    CreateGroup(nullptr);
    return (0);
}
