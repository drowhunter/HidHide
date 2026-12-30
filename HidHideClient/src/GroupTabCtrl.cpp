// SPDX-License-Identifier: MIT
// GroupTabCtrl.cpp
#include "stdafx.h"
#include "GroupTabCtrl.h"
#include "Logging.h"

#include <uxtheme.h>
#include <vsstyle.h>
#pragma comment(lib, "UxTheme.lib")

namespace
{
    // The check-box images in the order in which they are added to the image list
    enum class TAB_IMAGE
    {
        UNCHECKED,
        MIXED,
        CHECKED,
        DISABLED
    };

    constexpr auto CheckBoxSize{ 16 };

    // Draw a check-box using the current theme (if any)
    void DrawCheckBox(_In_ CDC& dc, _In_ HTHEME theme, _In_ CRect rect, _In_ CHECKBOX_IMAGE image)
    {
        auto themeState{ CBS_UNCHECKEDNORMAL };
        UINT classicState{ DFCS_BUTTONCHECK };
        switch (image)
        {
        case CHECKBOX_IMAGE::MIXED:    themeState = CBS_MIXEDNORMAL;       classicState = (DFCS_BUTTON3STATE | DFCS_CHECKED); break;
        case CHECKBOX_IMAGE::CHECKED:  themeState = CBS_CHECKEDNORMAL;     classicState = (DFCS_BUTTONCHECK | DFCS_CHECKED);  break;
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

    // The tab control treats an ampersand as a prefix character
    std::wstring EscapeAmpersands(_In_ std::wstring const& label)
    {
        std::wstring result;
        for (auto const value : label) result.append((L'&' == value) ? 2 : 1, value);
        return (result);
    }

    // Convert the state into an image index
    int ImageIndex(_In_ HidHide::HiddenState state, _In_ bool enabled) noexcept
    {
        auto image{ TAB_IMAGE::UNCHECKED };
        if (!enabled) image = TAB_IMAGE::DISABLED;
        else if (HidHide::HiddenState::SOME == state) image = TAB_IMAGE::MIXED;
        else if (HidHide::HiddenState::ALL == state) image = TAB_IMAGE::CHECKED;
        return (static_cast<int>(image));
    }
}

IMPLEMENT_DYNAMIC(CGroupTabCtrl, CTabCtrl)

#pragma warning(push)
#pragma warning(disable: 26454 28213) // Warnings caused by Microsoft MFC macros
BEGIN_MESSAGE_MAP(CGroupTabCtrl, CTabCtrl)
    ON_WM_LBUTTONDOWN()
    ON_WM_LBUTTONDBLCLK()
END_MESSAGE_MAP()
#pragma warning(pop)

_Use_decl_annotations_
void CreateCheckBoxImages(HWND hWnd, std::vector<CHECKBOX_IMAGE> const& images, CImageList& imageList)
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

void CGroupTabCtrl::CreateCheckBoxes()
{
    TRACE_ALWAYS(L"");
    CreateCheckBoxImages(m_hWnd, { CHECKBOX_IMAGE::UNCHECKED, CHECKBOX_IMAGE::MIXED, CHECKBOX_IMAGE::CHECKED, CHECKBOX_IMAGE::UNCHECKED_DISABLED }, m_CheckBoxes);
    SetImageList(&m_CheckBoxes);

    // Tabs reserve room for an image, so allow the plus tab to be narrow
    SetMinTabWidth(CheckBoxSize);
}

_Use_decl_annotations_
void CGroupTabCtrl::InsertPlainTab(int index, std::wstring const& label)
{
    TRACE_ALWAYS(L"");
    if (-1 == InsertItem(TCIF_TEXT | TCIF_IMAGE, index, EscapeAmpersands(label).c_str(), -1, 0)) THROW_WIN32(ERROR_INVALID_PARAMETER);
}

_Use_decl_annotations_
void CGroupTabCtrl::InsertCheckBoxTab(int index, std::wstring const& label)
{
    TRACE_ALWAYS(L"");
    if (-1 == InsertItem(TCIF_TEXT | TCIF_IMAGE, index, EscapeAmpersands(label).c_str(), ImageIndex(HidHide::HiddenState::NONE, false), 0)) THROW_WIN32(ERROR_INVALID_PARAMETER);
}

_Use_decl_annotations_
void CGroupTabCtrl::UpdateCheckBoxTab(int index, std::wstring const& label, HidHide::HiddenState state, bool enabled)
{
    TRACE_ALWAYS(L"");
    auto text{ EscapeAmpersands(label) };
    auto const image{ ImageIndex(state, enabled) };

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

_Use_decl_annotations_
bool CGroupTabCtrl::ProcessCheckBoxClick(CPoint point)
{
    TCHITTESTINFO hitTestInfo{ point, 0 };
    auto const index{ HitTest(&hitTestInfo) };
    if ((-1 == index) || (TCHT_ONITEMICON != hitTestInfo.flags)) return (false);

    TCITEMW item{};
    item.mask = TCIF_IMAGE;
    if ((FALSE == GetItem(index, &item)) || (-1 == item.iImage)) return (false);

    // Without devices there is nothing to toggle so treat it as an ordinary click
    if (static_cast<int>(TAB_IMAGE::DISABLED) == item.iImage) return (false);

    GetParent()->SendMessageW(WM_APP_TAB_CHECKBOX_CLICKED, static_cast<WPARAM>(index), 0);
    return (true);
}

_Use_decl_annotations_
void CGroupTabCtrl::OnLButtonDown(UINT nFlags, CPoint point)
{
    TRACE_ALWAYS(L"");
    if (!ProcessCheckBoxClick(point)) CTabCtrl::OnLButtonDown(nFlags, point);
}

_Use_decl_annotations_
void CGroupTabCtrl::OnLButtonDblClk(UINT nFlags, CPoint point)
{
    TRACE_ALWAYS(L"");
    if (!ProcessCheckBoxClick(point)) CTabCtrl::OnLButtonDblClk(nFlags, point);
}
