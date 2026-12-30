// SPDX-License-Identifier: MIT
// GroupTabCtrl.cpp
#include "stdafx.h"
#include "GroupTabCtrl.h"
#include "Logging.h"

namespace
{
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
void CGroupTabCtrl::InsertTab(int index, std::wstring const& label)
{
    TRACE_ALWAYS(L"");
    if (-1 == InsertItem(index, EscapeAmpersands(label).c_str())) THROW_WIN32(ERROR_INVALID_PARAMETER);
}

_Use_decl_annotations_
void CGroupTabCtrl::RenameTab(int index, std::wstring const& label)
{
    TRACE_ALWAYS(L"");
    auto text{ EscapeAmpersands(label) };
    TCITEMW item{};
    item.mask    = TCIF_TEXT;
    item.pszText = text.data();
    if (FALSE == SetItem(index, &item)) THROW_WIN32(ERROR_INVALID_PARAMETER);
}

_Use_decl_annotations_
int CGroupTabCtrl::TabFromScreenPoint(CPoint point) const
{
    ScreenToClient(&point);
    TCHITTESTINFO hitTestInfo{ point, 0 };
    return (HitTest(&hitTestInfo));
}
