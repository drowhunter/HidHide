// SPDX-License-Identifier: MIT
// GroupNameDlg.cpp
#include "stdafx.h"
#include "GroupNameDlg.h"
#include "Utils.h"
#include "Logging.h"

IMPLEMENT_DYNAMIC(CGroupNameDlg, CDialogEx)

#pragma warning(push)
#pragma warning(disable: 26454 28213) // Warnings caused by Microsoft MFC macros
BEGIN_MESSAGE_MAP(CGroupNameDlg, CDialogEx)
    ON_EN_CHANGE(IDC_EDIT_GROUP_NAME, &CGroupNameDlg::OnEnChangeName)
END_MESSAGE_MAP()
#pragma warning(pop)

_Use_decl_annotations_
CGroupNameDlg::CGroupNameDlg(HidHide::DeviceGroups const& groups, size_t index, CWnd* pParent)
    : CDialogEx(IDD_DIALOG_GROUP_NAME, pParent)
    , m_Groups{ groups }
    , m_Index{ index }
    , m_Name{ (index < groups.size()) ? groups.at(index).name : L"" }
    , m_Edit{}
    , m_Label{}
    , m_Ok{}
    , m_Cancel{}
{
    TRACE_ALWAYS(L"");
}

std::wstring const& CGroupNameDlg::Name() const noexcept
{
    return (m_Name);
}

_Use_decl_annotations_
void CGroupNameDlg::DoDataExchange(CDataExchange* pDX)
{
    TRACE_ALWAYS(L"");
    CDialogEx::DoDataExchange(pDX);
    DDX_Control(pDX, IDC_EDIT_GROUP_NAME,   m_Edit);
    DDX_Control(pDX, IDC_STATIC_GROUP_NAME, m_Label);
    DDX_Control(pDX, IDOK,                  m_Ok);
    DDX_Control(pDX, IDCANCEL,              m_Cancel);
}

BOOL CGroupNameDlg::OnInitDialog()
{
    TRACE_ALWAYS(L"");
    CDialogEx::OnInitDialog();

    // Apply the labels from the string table
    SetWindowTextW(HidHide::StringTable((m_Index < m_Groups.size()) ? IDS_DIALOG_GROUP_RENAME : IDS_DIALOG_GROUP_NEW).c_str());
    m_Ok.SetWindowTextW(HidHide::StringTable(IDS_STATIC_MESSAGEBOX_OK).c_str());
    m_Cancel.SetWindowTextW(HidHide::StringTable(IDS_STATIC_MESSAGEBOX_CANCEL).c_str());

    m_Edit.SetLimitText(static_cast<UINT>(HidHide::MaximumGroupNameLength));
    m_Edit.SetWindowTextW(m_Name.c_str());
    m_Edit.SetSel(0, -1);
    Validate();

    return (TRUE);
}

void CGroupNameDlg::Validate()
{
    CString text;
    m_Edit.GetWindowTextW(text);
    m_Name = HidHide::NormalizeGroupName(text.GetString());
    auto const inUse{ HidHide::GroupNameIsInUse(m_Groups, m_Name, m_Index) };
    m_Label.SetWindowTextW(HidHide::StringTable(inUse ? IDS_STATIC_GROUP_NAME_IN_USE : IDS_STATIC_GROUP_NAME).c_str());
    m_Ok.EnableWindow((HidHide::GroupNameIsValid(m_Name)) && (!inUse));
}

void CGroupNameDlg::OnEnChangeName()
{
    TRACE_ALWAYS(L"");
    Validate();
}
