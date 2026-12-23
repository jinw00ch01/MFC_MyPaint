#pragma once

#include "Tool.h"

// 사각형 영역을 고르고, 고른 영역 안쪽을 끌면 옮긴다. Ctrl을 누르고 끌면 복사본을 남긴다.
class SelectTool : public Tool
{
public:
    using Tool::Tool;

    void OnPress(const PointerEvent& e) override;
    void OnDrag(const PointerEvent& e) override;
    void OnRelease(const PointerEvent& e) override;
    void Cancel() override;
    HCURSOR Cursor(CPoint imagePoint) const override;

private:
    bool m_moving = false; // false면 새 영역을 고르는 중
    bool m_leaveCopy = false;
    CPoint m_start;
    CPoint m_selectionStart;
};
