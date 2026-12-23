#include "pch.h"
#include "DrawingTools.h"

#include "CanvasView.h"

#ifdef _DEBUG
#define new DEBUG_NEW
#endif

namespace
{

// 가장자리를 부드럽게 처리한 둥근 선.
void DrawSoftLine(DibImage& image, CPoint from, CPoint to, int width, COLORREF color)
{
    DibDC dc(image);
    Gdiplus::Graphics graphics(dc.GetSafeHdc());
    graphics.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
    const Gdiplus::Color ink(GetRValue(color), GetGValue(color), GetBValue(color));

    if (from == to) // 길이가 0인 선은 그려지지 않으므로 점을 찍는다.
    {
        const Gdiplus::SolidBrush brush(ink);
        const float radius = width / 2.0f;
        graphics.FillEllipse(&brush, from.x - radius, from.y - radius, static_cast<float>(width),
            static_cast<float>(width));
        return;
    }
    Gdiplus::Pen pen(ink, static_cast<float>(width));
    pen.SetStartCap(Gdiplus::LineCapRound);
    pen.SetEndCap(Gdiplus::LineCapRound);
    graphics.DrawLine(&pen, Gdiplus::Point(from.x, from.y), Gdiplus::Point(to.x, to.y));
}

} // namespace

// ---------------------------------------------------------------- 연필, 브러시, 지우개

FreehandTool::FreehandTool(CCanvasView& canvas, ToolType type) : Tool(canvas), m_type(type)
{
}

void FreehandTool::OnPress(const PointerEvent& e)
{
    const bool useColor2 = e.rightButton || m_type == ToolType::Eraser;
    m_color = useColor2 ? m_settings.color2 : m_settings.color1;
    m_document.BeginEdit();
    m_last = e.point;
    DrawTo(e.point);
}

void FreehandTool::OnDrag(const PointerEvent& e)
{
    DrawTo(e.point);
}

void FreehandTool::OnRelease(const PointerEvent& /*e*/)
{
    m_document.EndEdit();
}

void FreehandTool::Cancel()
{
    m_document.CancelEdit();
}

void FreehandTool::DrawTo(CPoint point)
{
    DibImage& image = m_document.EditImage();
    const int width = m_settings.width;
    if (m_type == ToolType::Brush)
    {
        DrawSoftLine(image, m_last, point, width, m_color);
    }
    else
    {
        const core::BrushTip tip = m_type == ToolType::Eraser ? core::BrushTip::Square : core::BrushTip::Round;
        core::StampLine(image.View(), m_last.x, m_last.y, point.x, point.y, width, tip, ToPixel(m_color));
    }

    CRect changed(m_last, point);
    changed.NormalizeRect();
    changed.InflateRect(width / 2 + 2, width / 2 + 2);
    m_canvas.InvalidateImage(changed);
    m_last = point;
}

// ---------------------------------------------------------------- 채우기

void FillTool::OnPress(const PointerEvent& e)
{
    m_document.BeginEdit();
    const COLORREF color = e.rightButton ? m_settings.color2 : m_settings.color1;
    core::FloodFill(m_document.EditImage().View(), e.point.x, e.point.y, ToPixel(color));
    m_document.EndEdit();
    m_canvas.Invalidate(FALSE);
}

// ---------------------------------------------------------------- 스포이트

void PickerTool::OnPress(const PointerEvent& e)
{
    const DibImage image = m_document.Flattened();
    if (image.Bounds().PtInRect(e.point))
    {
        m_canvas.Listener().OnColorPicked(ToColorRef(image.View().At(e.point.x, e.point.y)), e.rightButton);
    }
}

// ---------------------------------------------------------------- 돋보기

void ZoomTool::OnPress(const PointerEvent& e)
{
    m_canvas.ZoomStep(e.rightButton ? -1 : 1, m_canvas.ImageToClient(e.point));
}
