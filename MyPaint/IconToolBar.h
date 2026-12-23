#pragma once

#include <vector>

// 도구 모음에 쓰는 그림. 대부분은 Windows 10과 11에 들어 있는 아이콘 글꼴
// (Segoe MDL2 Assets)의 글자이고, 글꼴에 없는 것만 직접 그린다.
enum class Icon : wchar_t
{
    New = 0xE7C3,
    Open = 0xE838,
    Save = 0xE74E,
    Undo = 0xE7A7,
    Redo = 0xE7A6,
    Cut = 0xE8C6,
    Copy = 0xE8C8,
    Paste = 0xE77F,
    Crop = 0xE7A8,
    RotateRight = 0xE7AD,
    FlipHorizontal = 0xE8AB,
    FlipVertical = 0xE8CB,
    ZoomIn = 0xE8A3,
    ZoomOut = 0xE71F,
    Inspect = 0xE7B3,
    Select = 0xEF20,
    Pencil = 0xE70F,
    Brush = 0xE76D,
    Eraser = 0xE75C,
    Picker = 0xEF3C,
    Text = 0xE8D3,
    Magnifier = 0xE71E,

    // 직접 그리는 아이콘
    RotateLeft = 1,
    Fill,
    Line,
    Rectangle,
    RoundRect,
    Ellipse,
    Triangle,
};

struct ToolButton
{
    UINT command = 0; // 0이면 구분선
    Icon icon = Icon::New;
    const wchar_t* tip = L"";
    BYTE style = BTNS_BUTTON;
};

// 화면 배율에 맞춰 아이콘을 그때그때 그리는 도구 모음.
// 단추를 누르면 메뉴와 같은 WM_COMMAND가 부모에게 가므로 처리기를 함께 쓴다.
class CIconToolBar : public CToolBarCtrl
{
public:
    // columns가 0이면 가로 한 줄, 아니면 그 열 수로 줄을 바꾼 세로 도구 상자.
    BOOL Create(CWnd* parent, UINT id, const std::vector<ToolButton>& buttons, int columns = 0);
    void UpdateDpi(); // 현재 DPI에 맞춰 아이콘과 단추 크기를 다시 만든다
    CSize PreferredSize() const;

private:
    CImageList m_images;
    std::vector<ToolButton> m_buttons; // 구분선 제외
    int m_columns = 0;
};
