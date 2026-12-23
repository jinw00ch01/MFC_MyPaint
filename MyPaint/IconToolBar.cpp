#include "pch.h"
#include "IconToolBar.h"

#ifdef _DEBUG
#define new DEBUG_NEW
#endif

namespace
{

constexpr int kIconSize = 20; // 96 DPI 기준
constexpr int kButtonSize = 32;

const Gdiplus::Color kIconColor(255, 45, 45, 45);

void DrawGlyph(Gdiplus::Graphics& graphics, wchar_t glyph, float size)
{
    const Gdiplus::FontFamily family(L"Segoe MDL2 Assets");
    const Gdiplus::Font font(&family, size * 0.86f, Gdiplus::FontStyleRegular, Gdiplus::UnitPixel);
    const Gdiplus::SolidBrush brush(kIconColor);
    Gdiplus::StringFormat format(Gdiplus::StringFormat::GenericTypographic());
    format.SetAlignment(Gdiplus::StringAlignmentCenter);
    format.SetLineAlignment(Gdiplus::StringAlignmentCenter);
    graphics.SetTextRenderingHint(Gdiplus::TextRenderingHintAntiAlias);
    graphics.DrawString(&glyph, 1, &font, Gdiplus::RectF(0, 0, size, size), &format, &brush);
}

// 글꼴에 없는 도형 아이콘을 20x20 좌표계에 그린다.
void DrawShapeIcon(Gdiplus::Graphics& graphics, Icon icon)
{
    using namespace Gdiplus;
    Pen pen(kIconColor, 1.5f);
    pen.SetLineJoin(LineJoinRound);

    switch (icon)
    {
    case Icon::Line:
        graphics.DrawLine(&pen, 3.0f, 17.0f, 17.0f, 3.0f);
        break;
    case Icon::Rectangle:
        graphics.DrawRectangle(&pen, 2.5f, 4.5f, 15.0f, 11.0f);
        break;
    case Icon::RoundRect:
    {
        GraphicsPath path;
        path.AddArc(2.5f, 4.5f, 6.0f, 6.0f, 180.0f, 90.0f);
        path.AddArc(11.5f, 4.5f, 6.0f, 6.0f, 270.0f, 90.0f);
        path.AddArc(11.5f, 9.5f, 6.0f, 6.0f, 0.0f, 90.0f);
        path.AddArc(2.5f, 9.5f, 6.0f, 6.0f, 90.0f, 90.0f);
        path.CloseFigure();
        graphics.DrawPath(&pen, &path);
        break;
    }
    case Icon::Ellipse:
        graphics.DrawEllipse(&pen, 2.0f, 4.0f, 16.0f, 12.0f);
        break;
    case Icon::Triangle:
    {
        const PointF corners[]{ { 10.0f, 3.5f }, { 17.5f, 16.5f }, { 2.5f, 16.5f } };
        graphics.DrawPolygon(&pen, corners, 3);
        break;
    }
    case Icon::Fill: // 기울어진 페인트 통과 떨어지는 물감 한 방울
    {
        const PointF bucket[]{ { 8.5f, 3.5f }, { 15.0f, 10.0f }, { 8.5f, 16.5f }, { 2.0f, 10.0f } };
        const PointF paint[]{ { 2.0f, 10.0f }, { 15.0f, 10.0f }, { 8.5f, 16.5f } };
        const SolidBrush blue(Color(255, 0, 120, 215));
        graphics.FillPolygon(&blue, paint, 3);
        graphics.DrawPolygon(&pen, bucket, 4);
        graphics.DrawLine(&pen, 8.5f, 3.5f, 6.5f, 1.5f);
        GraphicsPath drop;
        const PointF dropPoints[]{ { 17.0f, 11.0f }, { 18.8f, 15.0f }, { 17.0f, 17.2f }, { 15.2f, 15.0f } };
        drop.AddClosedCurve(dropPoints, 4, 0.4f);
        graphics.FillPath(&blue, &drop);
        break;
    }
    default:
        ASSERT(FALSE);
        break;
    }
}

// 배경이 투명한 32비트 아이콘 비트맵을 만든다.
HBITMAP CreateIconBitmap(Icon icon, int size)
{
    Gdiplus::Bitmap bitmap(size, size, PixelFormat32bppARGB);
    {
        Gdiplus::Graphics graphics(&bitmap);
        graphics.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
        const float side = static_cast<float>(size);
        if (icon == Icon::RotateLeft)
        {
            graphics.ScaleTransform(-1.0f, 1.0f); // 오른쪽 회전 글자를 좌우로 뒤집는다.
            graphics.TranslateTransform(-side, 0.0f);
            DrawGlyph(graphics, static_cast<wchar_t>(Icon::RotateRight), side);
        }
        else if (static_cast<wchar_t>(icon) >= 0xE000)
        {
            DrawGlyph(graphics, static_cast<wchar_t>(icon), side);
        }
        else
        {
            graphics.ScaleTransform(side / kIconSize, side / kIconSize);
            DrawShapeIcon(graphics, icon);
        }
    }
    HBITMAP result = nullptr;
    bitmap.GetHBITMAP(Gdiplus::Color(0, 0, 0, 0), &result);
    return result;
}

} // namespace

BOOL CIconToolBar::Create(CWnd* parent, UINT id, const std::vector<ToolButton>& buttons, int columns)
{
    const DWORD style = WS_CHILD | WS_VISIBLE | TBSTYLE_FLAT | TBSTYLE_TOOLTIPS | CCS_NODIVIDER | CCS_NORESIZE
        | CCS_NOPARENTALIGN | (columns > 0 ? TBSTYLE_WRAPABLE : 0);
    if (!CToolBarCtrl::Create(style, CRect(0, 0, 0, 0), parent, id))
    {
        return FALSE;
    }
    SetButtonStructSize(sizeof(TBBUTTON));
    SetMaxTextRows(0); // 단추에는 글을 표시하지 않고 풍선 도움말로만 보여 준다.
    m_columns = columns;

    std::vector<TBBUTTON> items;
    int column = 0;
    for (const ToolButton& button : buttons)
    {
        TBBUTTON item{};
        if (button.command == 0)
        {
            item.fsStyle = BTNS_SEP;
            if (columns > 0 && !items.empty())
            {
                items.back().fsState |= TBSTATE_WRAP;
                item.fsState = TBSTATE_WRAP;
                column = 0;
            }
        }
        else
        {
            item.iBitmap = static_cast<int>(m_buttons.size());
            item.idCommand = static_cast<int>(button.command);
            item.fsState = TBSTATE_ENABLED;
            item.fsStyle = button.style;
            item.iString = reinterpret_cast<INT_PTR>(button.tip);
            if (columns > 0 && ++column == columns)
            {
                item.fsState |= TBSTATE_WRAP;
                column = 0;
            }
            m_buttons.push_back(button);
        }
        items.push_back(item);
    }
    UpdateDpi();
    // CToolBarCtrl::AddButtons는 유니코드 빌드에서도 ANSI 메시지를 보내(afxv_w32.h) 한글 도움말이 깨진다.
    return static_cast<BOOL>(SendMessage(TB_ADDBUTTONSW, items.size(), reinterpret_cast<LPARAM>(items.data())));
}

void CIconToolBar::UpdateDpi()
{
    const int dpi = static_cast<int>(::GetDpiForWindow(GetSafeHwnd()));
    const int iconSize = ::MulDiv(kIconSize, dpi, 96);
    const int buttonSize = ::MulDiv(kButtonSize, dpi, 96);

    CImageList images;
    images.Create(iconSize, iconSize, ILC_COLOR32, static_cast<int>(m_buttons.size()), 1);
    for (const ToolButton& button : m_buttons)
    {
        CBitmap bitmap;
        bitmap.Attach(CreateIconBitmap(button.icon, iconSize));
        images.Add(&bitmap, RGB(0, 0, 0));
    }

    SetBitmapSize(CSize(iconSize, iconSize));
    SetImageList(&images); // 새 목록을 먼저 연결한 다음 예전 목록을 지운다.
    m_images.DeleteImageList();
    m_images.Attach(images.Detach());
    SetButtonSize(CSize(buttonSize, buttonSize));
}

CSize CIconToolBar::PreferredSize() const
{
    CRect bounds(0, 0, 0, 0);
    const int count = GetButtonCount();
    for (int i = 0; i < count; ++i)
    {
        CRect item;
        if (GetItemRect(i, &item))
        {
            bounds.UnionRect(&bounds, &item);
        }
    }
    return bounds.Size();
}
