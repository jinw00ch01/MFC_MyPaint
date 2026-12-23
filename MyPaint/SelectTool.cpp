#include "pch.h"
#include "SelectTool.h"

#include "CanvasView.h"

#ifdef _DEBUG
#define new DEBUG_NEW
#endif

void SelectTool::OnPress(const PointerEvent& e)
{
    m_start = e.point;
    m_moving = m_document.HasSelection() && m_document.Selection().PtInRect(e.point);
    if (m_moving)
    {
        m_leaveCopy = e.ctrl;
        m_selectionStart = m_document.Selection().TopLeft();
    }
    else
    {
        m_document.Deselect();
        m_canvas.Invalidate(FALSE);
    }
}

void SelectTool::OnDrag(const PointerEvent& e)
{
    if (m_moving)
    {
        const CPoint target = m_selectionStart + (e.point - m_start);
        if (target == m_document.Selection().TopLeft())
        {
            return; // 실제로 움직이기 전에는 그림에서 떼어 내지 않는다.
        }
        m_document.LiftSelection(m_settings.color2);
        if (m_leaveCopy)
        {
            m_document.StampSelection(); // 떼어 낸 자리에 복사본을 남긴다.
            m_leaveCopy = false;
        }
        m_document.MoveSelectionTo(target);
    }
    else
    {
        CRect area(m_start, e.point);
        area.NormalizeRect();
        if (area.Width() > 0 || area.Height() > 0)
        {
            area.right += 1; // 마우스가 가리키는 픽셀까지 포함한다.
            area.bottom += 1;
        }
        if (e.shift)
        {
            const int side = std::max(area.Width(), area.Height());
            area.left = e.point.x < m_start.x ? area.right - side : area.left;
            area.top = e.point.y < m_start.y ? area.bottom - side : area.top;
            area.right = area.left + side;
            area.bottom = area.top + side;
        }
        m_document.Select(area);
    }
    m_canvas.Invalidate(FALSE);
}

void SelectTool::OnRelease(const PointerEvent& e)
{
    OnDrag(e);
    m_moving = false;
}

void SelectTool::Cancel()
{
    if (m_moving && m_document.IsFloating())
    {
        m_document.MoveSelectionTo(m_selectionStart); // 끄는 중이었으면 끌기 전 자리로 되돌린다.
    }
    m_moving = false;
    m_document.Deselect();
}

HCURSOR SelectTool::Cursor(CPoint imagePoint) const
{
    const bool overSelection = m_document.HasSelection() && m_document.Selection().PtInRect(imagePoint);
    return ::LoadCursor(nullptr, overSelection ? IDC_SIZEALL : IDC_CROSS);
}
