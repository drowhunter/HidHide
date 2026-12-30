// SPDX-License-Identifier: MIT
// GroupTabCtrl.cpp
#include "stdafx.h"
#include "GroupTabCtrl.h"
#include "DeviceGroups.h"
#include "resource.h"
#include "Logging.h"

namespace
{
    constexpr auto IconSize{ 16 };

    // The icons in the order in which they are added to the image list
    constexpr auto IconOpen{ 0 };
    constexpr auto IconClosed{ 1 };

    // The tab control treats an ampersand as a prefix character
    std::wstring EscapeAmpersands(_In_ std::wstring const& label)
    {
        std::wstring result;
        for (auto const value : label) result.append((L'&' == value) ? 2 : 1, value);
        return (result);
    }
}

IMPLEMENT_DYNAMIC(CGroupTabCtrl, CTabCtrl)

_Use_decl_annotations_
void CreateIconImages(std::vector<int> const& iconIds, CImageList& imageList)
{
    TRACE_ALWAYS(L"");
    if (FALSE == imageList.Create(IconSize, IconSize, (ILC_COLOR32 | ILC_MASK), static_cast<int>(iconIds.size()), 1)) THROW_WIN32(ERROR_INVALID_PARAMETER);
    for (auto const iconId : iconIds)
    {
        auto const icon{ static_cast<HICON>(::LoadImageW(AfxGetApp()->m_hInstance, MAKEINTRESOURCEW(iconId), IMAGE_ICON, IconSize, IconSize, LR_DEFAULTCOLOR)) };
        if (nullptr == icon) THROW_WIN32_LAST_ERROR;
        auto const index{ imageList.Add(icon) };
        ::DestroyIcon(icon);
        if (-1 == index) THROW_WIN32(ERROR_INVALID_PARAMETER);
    }
}

void CGroupTabCtrl::CreateIcons()
{
    TRACE_ALWAYS(L"");
    CreateIconImages({ IDI_ICON_BLACKLIST_EYE_OPEN, IDI_ICON_BLACKLIST_EYE_CLOSED }, m_Icons);
    SetImageList(&m_Icons);

    // Tabs reserve room for an icon, so allow the plus tab to be narrow
    SetMinTabWidth(IconSize);
}

_Use_decl_annotations_
void CGroupTabCtrl::InsertPlainTab(int index, std::wstring const& label)
{
    TRACE_ALWAYS(L"");
    if (-1 == InsertItem(index, EscapeAmpersands(label).c_str(), -1)) THROW_WIN32(ERROR_INVALID_PARAMETER);
}

_Use_decl_annotations_
void CGroupTabCtrl::InsertGroupTab(int index, std::wstring const& label)
{
    TRACE_ALWAYS(L"");
    if (-1 == InsertItem(index, EscapeAmpersands(label).c_str(), IconOpen)) THROW_WIN32(ERROR_INVALID_PARAMETER);
}

_Use_decl_annotations_
void CGroupTabCtrl::UpdateGroupTab(int index, std::wstring const& label, bool hidden)
{
    TRACE_ALWAYS(L"");
    auto text{ EscapeAmpersands(label) };
    auto const image{ hidden ? IconClosed : IconOpen };

    // Avoid flicker by only updating the tab on changes
    WCHAR buffer[(2 * HidHide::MaximumGroupNameLength) + 1]{};
    TCITEMW current{};
    current.mask       = (TCIF_TEXT | TCIF_IMAGE);
    current.pszText    = buffer;
    current.cchTextMax = _countof(buffer);
    if ((FALSE != GetItem(index, &current)) && (current.iImage == image) && (text == current.pszText)) return;

    TCITEMW item{};
    item.mask    = (TCIF_TEXT | TCIF_IMAGE);
    item.pszText = text.data();
    item.iImage  = image;
    if (FALSE == SetItem(index, &item)) THROW_WIN32(ERROR_INVALID_PARAMETER);
}

_Use_decl_annotations_
int CGroupTabCtrl::TabFromScreenPoint(CPoint point) const
{
    ScreenToClient(&point);
    TCHITTESTINFO hitTestInfo{ point, 0 };
    return (HitTest(&hitTestInfo));
}
