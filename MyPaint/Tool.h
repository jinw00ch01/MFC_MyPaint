#pragma once

#include <memory>

class CCanvasView;
class PaintDocument;

// 순서는 Resource.h의 ID_TOOL_SELECT부터 이어지는 명령 번호와 같아야 한다.
enum class ToolType
{
    Select,
    Pencil,
    Brush,
    Eraser,
    Fill,
    Picker,
    Text,
    Zoom,
    Line,
    Rectangle,
    RoundRect,
    Ellipse,
    Triangle,
    Count,
};

// 도구가 그릴 때 참고하는 설정. 주 대화 상자가 값을 바꾼다.
struct DrawSettings
{
    COLORREF color1 = RGB(0, 0, 0);       // 왼쪽 단추로 그리는 색, 도형 테두리
    COLORREF color2 = RGB(255, 255, 255); // 오른쪽 단추로 그리는 색, 도형 안쪽, 지운 자리
    int width = 3;
    bool outline = true;
    bool fill = false;
    LOGFONT font{};                       // lfHeight는 그림 픽셀 단위
};

// 캔버스가 도구에 전달하는 마우스 상태.
struct PointerEvent
{
    CPoint point; // 그림 좌표
    bool rightButton = false;
    bool shift = false;
    bool ctrl = false;
};

// 모든 도구의 공통 인터페이스(전략 패턴).
// 캔버스는 지금 어떤 도구인지 모른 채 누름, 끌기, 놓기만 전달한다.
class Tool
{
public:
    explicit Tool(CCanvasView& canvas);
    virtual ~Tool() = default;
    Tool(const Tool&) = delete;
    Tool& operator=(const Tool&) = delete;

    virtual void OnPress(const PointerEvent& e) = 0;
    virtual void OnDrag(const PointerEvent& /*e*/) {}
    virtual void OnRelease(const PointerEvent& /*e*/) {}

    virtual void Cancel() {}            // Esc를 눌렀거나 끌던 중에 마우스를 빼앗겼을 때
    virtual void Finish() {}            // 다른 도구나 명령으로 넘어가기 전에 하던 일을 확정
    virtual void OnViewChanged() {}     // 배율이나 스크롤 위치가 바뀌었을 때
    virtual void OnSettingsChanged() {} // 색, 굵기, 글꼴이 바뀌었을 때
    virtual void DrawOverlay(CDC& /*dc*/) const {} // 그림에는 남지 않는 안내선
    virtual HCURSOR Cursor(CPoint imagePoint) const;

protected:
    CCanvasView& m_canvas;
    PaintDocument& m_document;
    const DrawSettings& m_settings;
};

std::unique_ptr<Tool> CreateTool(ToolType type, CCanvasView& canvas);
