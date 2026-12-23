#include "pch.h"
#include "ShapeTool.h"

#include "CanvasView.h"

#ifdef _DEBUG
#define new DEBUG_NEW
#endif

ShapeTool::ShapeTool(CCanvasView& canvas, ToolType type) : Tool(canvas), m_type(type)
{
}

void ShapeTool::OnPress(const PointerEvent& e)
{
    m_document.BeginEdit();
    m_start = e.point;
    m_swapColors = e.rightButton;
    m_drawn.SetRectEmpty();
}

void ShapeTool::OnDrag(const PointerEvent& e)
{
    const CRect previous = m_drawn;
    m_document.RevertPart(previous);

    const CPoint end = e.shift ? Constrain(e.point) : e.point;
    CRect box(m_start, end);
    box.NormalizeRect();
    box.right += 1; // CRect는 오른쪽과 아래 끝을 포함하지 않으므로 끝점까지 넣는다.
    box.bottom += 1;

    DibImage& image = m_document.EditImage();
    if (m_type == ToolType::Line)
    {
        const COLORREF color = m_swapColors ? m_settings.color2 : m_settings.color1;
        core::StampLine(image.View(), m_start.x, m_start.y, end.x, end.y, m_settings.width, core::BrushTip::Round,
            ToPixel(color));
    }
    else
    {
        DibDC dc(image);
        DrawClosedShape(dc, box);
    }

    const int margin = m_settings.width / 2 + 2;
    m_drawn = box;
    m_drawn.InflateRect(margin, margin);

    CRect changed;
    changed.UnionRect(previous, m_drawn);
    m_canvas.InvalidateImage(changed);
}

void ShapeTool::OnRelease(const PointerEvent& e)
{
    if (m_drawn.IsRectEmpty() && e.point == m_start)
    {
        m_document.CancelEdit(); // 끌지 않고 누르기만 했으면 아무것도 그리지 않는다.
        return;
    }
    OnDrag(e); // 마지막 위치와 Shift 상태로 한 번 더 그려 확정한다.
    m_document.EndEdit();
}

void ShapeTool::Cancel()
{
    m_document.CancelEdit();
}

CPoint ShapeTool::Constrain(CPoint end) const
{
    const int dx = end.x - m_start.x;
    const int dy = end.y - m_start.y;
    const int length = std::max(std::abs(dx), std::abs(dy));
    const int signX = dx < 0 ? -1 : 1;
    const int signY = dy < 0 ? -1 : 1;

    if (m_type == ToolType::Line)
    {
        // 기울기가 0.5보다 작으면 가로, 2보다 크면 세로, 그 사이는 45도로 맞춘다.
        if (2 * std::abs(dy) < std::abs(dx))
        {
            return CPoint(end.x, m_start.y);
        }
        if (2 * std::abs(dx) < std::abs(dy))
        {
            return CPoint(m_start.x, end.y);
        }
    }
    return CPoint(m_start.x + signX * length, m_start.y + signY * length);
}

void ShapeTool::DrawClosedShape(CDC& dc, const CRect& box) const
{
    const COLORREF outlineColor = m_swapColors ? m_settings.color2 : m_settings.color1;
    const COLORREF fillColor = m_swapColors ? m_settings.color1 : m_settings.color2;

    CPen pen;
    if (!m_settings.outline)
    {
        // 펜이 없으면 GDI가 오른쪽과 아래를 1픽셀 덜 칠하므로, 채우기 색 펜으로 크기를 맞춘다.
        pen.CreatePen(PS_SOLID, 1, fillColor);
    }
    else if (m_settings.width == 1)
    {
        pen.CreatePen(PS_SOLID, 1, outlineColor);
    }
    else
    {
        const bool sharpCorner = m_type == ToolType::Rectangle;
        const LOGBRUSH ink{ BS_SOLID, outlineColor, 0 };
        pen.CreatePen(PS_GEOMETRIC | PS_SOLID | PS_ENDCAP_ROUND | (sharpCorner ? PS_JOIN_MITER : PS_JOIN_ROUND),
            m_settings.width, &ink);
    }

    CBrush brush;
    if (m_settings.fill)
    {
        brush.CreateSolidBrush(fillColor);
    }
    else
    {
        brush.CreateStockObject(NULL_BRUSH);
    }

    CPen* oldPen = dc.SelectObject(&pen);
    CBrush* oldBrush = dc.SelectObject(&brush);
    switch (m_type)
    {
    case ToolType::Rectangle:
        dc.Rectangle(box);
        break;
    case ToolType::RoundRect:
    {
        const int corner = std::max(4, std::min(box.Width(), box.Height()) / 3);
        dc.RoundRect(box, CPoint(corner, corner));
        break;
    }
    case ToolType::Ellipse:
        dc.Ellipse(box);
        break;
    case ToolType::Triangle:
    {
        const POINT corners[]{
            { (box.left + box.right - 1) / 2, box.top }, { box.right - 1, box.bottom - 1 }, { box.left, box.bottom - 1 }
        };
        dc.Polygon(corners, 3);
        break;
    }
    default:
        ASSERT(FALSE);
        break;
    }
    dc.SelectObject(oldBrush);
    dc.SelectObject(oldPen);
}
