#pragma once

#include "Tool.h"

// 선, 사각형, 둥근 사각형, 타원, 삼각형.
// 끄는 동안 직전 미리 보기를 되돌리고 새로 그리므로, 미리 보기와 최종 결과가 항상 같다.
class ShapeTool : public Tool
{
public:
    ShapeTool(CCanvasView& canvas, ToolType type);

    void OnPress(const PointerEvent& e) override;
    void OnDrag(const PointerEvent& e) override;
    void OnRelease(const PointerEvent& e) override;
    void Cancel() override;

private:
    CPoint Constrain(CPoint end) const; // Shift: 정사각형, 정원, 45도 단위 선
    void DrawClosedShape(CDC& dc, const CRect& box) const;

    ToolType m_type;
    bool m_swapColors = false;
    CPoint m_start;
    CRect m_drawn{ 0, 0, 0, 0 }; // 지금 미리 보기가 차지한 영역
};
