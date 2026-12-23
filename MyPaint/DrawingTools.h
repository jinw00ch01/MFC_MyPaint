#pragma once

#include "Tool.h"

// 연필, 브러시, 지우개: 마우스가 지나간 길을 따라 그린다.
//  - 연필: 가장자리가 또렷한 둥근 선
//  - 브러시: 가장자리를 부드럽게 처리한 둥근 선
//  - 지우개: 색 2로 칠하는 네모난 붓
class FreehandTool : public Tool
{
public:
    FreehandTool(CCanvasView& canvas, ToolType type);

    void OnPress(const PointerEvent& e) override;
    void OnDrag(const PointerEvent& e) override;
    void OnRelease(const PointerEvent& e) override;
    void Cancel() override;

private:
    void DrawTo(CPoint point);

    ToolType m_type;
    COLORREF m_color = 0;
    CPoint m_last;
};

// 이어진 같은 색 영역을 채운다.
class FillTool : public Tool
{
public:
    using Tool::Tool;
    void OnPress(const PointerEvent& e) override;
};

// 그림에서 색을 골라 온다. 왼쪽 단추는 색 1, 오른쪽 단추는 색 2.
class PickerTool : public Tool
{
public:
    using Tool::Tool;
    void OnPress(const PointerEvent& e) override;
};

// 왼쪽 단추로 확대, 오른쪽 단추로 축소한다.
class ZoomTool : public Tool
{
public:
    using Tool::Tool;
    void OnPress(const PointerEvent& e) override;
};
