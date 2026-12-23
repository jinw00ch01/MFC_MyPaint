#include "pch.h"
#include "ColorPanel.h"

#ifdef _DEBUG
#define new DEBUG_NEW
#endif

namespace
{

// Windows 그림판과 같은 기본 색 20개.
constexpr COLORREF kPalette[]{
    RGB(0, 0, 0), RGB(127, 127, 127), RGB(136, 0, 21), RGB(237, 28, 36), RGB(255, 127, 39),
    RGB(255, 242, 0), RGB(34, 177, 76), RGB(0, 162, 232), RGB(63, 72, 204), RGB(163, 73, 164),
    RGB(255, 255, 255), RGB(195, 195, 195), RGB(185, 122, 87), RGB(255, 174, 201), RGB(255, 201, 14),
    RGB(239, 228, 176), RGB(181, 230, 29), RGB(153, 217, 234), RGB(112, 146, 190), RGB(200, 191, 231),
};
constexpr int kColumns = 10;
constexpr int kRows = 2;

// 96 DPI 기준 치수
constexpr int kSlotWidth = 34;
constexpr int kSlotGap = 4;
constexpr int kPaletteLeft = 2 * kSlotWidth + 2 * kSlotGap + 6;
constexpr int kSwatch = 20;
constexpr int kHeight = 2 * kSwatch + 4;

} // namespace

BEGIN_MESSAGE_MAP(CColorPanel, CWnd)
    ON_WM_PAINT()
    ON_WM_ERASEBKGND()
    ON_WM_LBUTTONDOWN()
    ON_WM_LBUTTONDBLCLK()
    ON_WM_RBUTTONDOWN()
END_MESSAGE_MAP()

BOOL CColorPanel::Create(CWnd* parent, UINT id)
{
    const CString className = AfxRegisterWndClass(CS_DBLCLKS, ::LoadCursor(nullptr, IDC_ARROW), nullptr, nullptr);
    return CWnd::CreateEx(0, className, L"색", WS_CHILD | WS_VISIBLE, CRect(0, 0, 0, 0), parent, id);
}

int CColorPanel::Scale(int value) const
{
    return ::MulDiv(value, static_cast<int>(::GetDpiForWindow(GetSafeHwnd())), 96);
}

CSize CColorPanel::PreferredSize() const
{
    return CSize(Scale(kPaletteLeft) + kColumns * Scale(kSwatch) + 1, Scale(kHeight));
}

void CColorPanel::SetColors(COLORREF color1, COLORREF color2)
{
    m_color1 = color1;
    m_color2 = color2;
    Invalidate(FALSE);
}

CRect CColorPanel::SlotRect(bool color2) const
{
    const int left = color2 ? Scale(kSlotWidth + kSlotGap) : 0;
    return CRect(CPoint(left, 0), CSize(Scale(kSlotWidth), Scale(kHeight)));
}

CRect CColorPanel::SwatchRect(int index) const
{
    const int size = Scale(kSwatch);
    const CPoint position(Scale(kPaletteLeft) + index % kColumns * size, Scale(1) + index / kColumns * (size + Scale(2)));
    return CRect(position, CSize(size - Scale(2), size - Scale(2)));
}

int CColorPanel::SwatchAt(CPoint point) const
{
    for (int i = 0; i < kColumns * kRows; ++i)
    {
        if (SwatchRect(i).PtInRect(point))
        {
            return i;
        }
    }
    return -1;
}

BOOL CColorPanel::OnEraseBkgnd(CDC* /*dc*/)
{
    return TRUE;
}

void CColorPanel::OnPaint()
{
    CPaintDC screen(this);
    CRect client;
    GetClientRect(&client);

    CDC dc;
    dc.CreateCompatibleDC(&screen);
    CBitmap bitmap;
    bitmap.CreateCompatibleBitmap(&screen, client.Width(), client.Height());
    CBitmap* oldBitmap = dc.SelectObject(&bitmap);
    dc.FillSolidRect(&client, ::GetSysColor(COLOR_BTNFACE));
    CFont* oldFont = dc.SelectObject(GetParent()->GetFont());

    const auto drawBox = [&](CRect rc, COLORREF fill, COLORREF border)
    {
        CBrush borderBrush(border);
        dc.FillRect(&rc, &borderBrush);
        rc.DeflateRect(Scale(1), Scale(1));
        dc.FillSolidRect(&rc, fill);
    };

    for (const bool color2 : { false, true })
    {
        CRect slot = SlotRect(color2);
        if (color2 == m_color2Active)
        {
            drawBox(slot, RGB(204, 228, 247), RGB(0, 120, 215)); // 바꿀 대상으로 고른 상자
        }
        CRect box = slot;
        box.DeflateRect(Scale(6), Scale(4), Scale(6), 0);
        box.bottom = box.top + box.Width();
        drawBox(box, color2 ? m_color2 : m_color1, RGB(110, 110, 110));

        CRect caption = slot;
        caption.top = box.bottom;
        dc.SetBkMode(TRANSPARENT);
        dc.SetTextColor(::GetSysColor(COLOR_BTNTEXT));
        dc.DrawText(color2 ? L"색 2" : L"색 1", &caption, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
    }

    for (int i = 0; i < kColumns * kRows; ++i)
    {
        drawBox(SwatchRect(i), kPalette[i], RGB(150, 150, 150));
    }

    screen.BitBlt(0, 0, client.Width(), client.Height(), &dc, 0, 0, SRCCOPY);
    dc.SelectObject(oldFont);
    dc.SelectObject(oldBitmap);
}

void CColorPanel::OnLButtonDown(UINT /*flags*/, CPoint point)
{
    for (const bool color2 : { false, true })
    {
        if (SlotRect(color2).PtInRect(point))
        {
            m_color2Active = color2;
            Invalidate(FALSE);
            return;
        }
    }
    const int swatch = SwatchAt(point);
    if (swatch >= 0 && onColorChosen)
    {
        onColorChosen(m_color2Active, kPalette[swatch]);
    }
}

void CColorPanel::OnLButtonDblClk(UINT flags, CPoint point)
{
    OnLButtonDown(flags, point);
    if (SwatchAt(point) < 0 && onEditRequested)
    {
        onEditRequested();
    }
}

void CColorPanel::OnRButtonDown(UINT /*flags*/, CPoint point)
{
    const int swatch = SwatchAt(point);
    if (swatch >= 0 && onColorChosen)
    {
        onColorChosen(true, kPalette[swatch]);
    }
}
