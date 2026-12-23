#pragma once

#include "PaintDocument.h"
#include "Tool.h"
#include "core/Inspector.h"

// 캔버스에서 일어난 일을 전달받는 쪽(주 대화 상자)이 구현한다.
class CanvasListener
{
public:
    virtual ~CanvasListener() = default;
    virtual void OnCanvasPointerMoved(const CPoint* imagePoint) = 0; // 그림 밖이면 nullptr
    virtual void OnCanvasViewChanged() = 0;                          // 배율이 바뀜
    virtual void OnCanvasChanged() = 0;                              // 그림이나 선택 영역이 바뀜
    virtual void OnColorPicked(COLORREF color, bool asColor2) = 0;
};

// 그림을 보여 주는 창. 배율과 스크롤을 관리하고, 마우스 입력을 그림 좌표로 바꿔 도구에 전달한다.
// 선택 테두리, 눈금선, 검사 결과는 화면에만 겹쳐 그리므로 그림 자체는 바뀌지 않는다.
class CCanvasView : public CWnd
{
public:
    CCanvasView(PaintDocument& document, const DrawSettings& settings, CanvasListener& listener);

    BOOL Create(CWnd* parent, UINT id);

    PaintDocument& Document() const { return m_document; }
    const DrawSettings& Settings() const { return m_settings; }
    CanvasListener& Listener() const { return m_listener; }

    // ---- 도구 ----
    void SetTool(ToolType type);
    void FinishTool(); // 입력 중인 글처럼 끝나지 않은 일을 확정한다
    void CancelTool(); // Esc: 끌기, 글 입력, 선택 영역을 취소한다
    void SettingsChanged();
    bool IsDragging() const { return m_drag != Drag::None; }

    // ---- 보기 ----
    double Zoom() const { return m_zoom; }
    void SetZoom(double zoom, CPoint anchor); // anchor가 가리키는 그림 위치를 제자리에 둔다
    void ZoomStep(int direction, CPoint anchor);
    void ZoomStep(int direction);
    void ZoomToFit();
    bool IsGridVisible() const { return m_showGrid; }
    void ShowGrid(bool show);
    CPoint VisibleTopLeft() const; // 화면 왼쪽 위에 보이는 그림 좌표

    CPoint ClientToImage(CPoint point) const;
    CPoint ImageToClient(CPoint point) const;
    CRect ImageToClient(const CRect& rc) const;

    // ---- 다시 그리기 ----
    void InvalidateImage(const CRect& imageRect);
    void NotifyChanged(); // 그림이나 선택 영역이 바뀐 뒤 화면과 주 대화 상자를 갱신한다
    void DrawDashedFrame(CDC& dc, const CRect& rc) const;

    // ---- 비전 검사 결과 겹쳐 보기 ----
    // result는 다음 호출 때까지 살아 있어야 한다. nullptr이면 겹쳐 그리지 않는다.
    void SetInspection(const core::InspectionResult* result, bool showBinary);
    void ShowBinary(bool show); // 원본 대신 이진화 영상을 보여 준다
    void HighlightDefect(int index); // -1이면 강조하지 않는다

protected:
    afx_msg void OnPaint();
    afx_msg BOOL OnEraseBkgnd(CDC* dc);
    afx_msg void OnSize(UINT type, int width, int height);
    afx_msg void OnHScroll(UINT code, UINT position, CScrollBar* bar);
    afx_msg void OnVScroll(UINT code, UINT position, CScrollBar* bar);
    afx_msg BOOL OnMouseWheel(UINT flags, short delta, CPoint screenPoint);
    afx_msg void OnMouseHWheel(UINT flags, short delta, CPoint screenPoint);
    afx_msg void OnLButtonDown(UINT flags, CPoint point);
    afx_msg void OnLButtonUp(UINT flags, CPoint point);
    afx_msg void OnRButtonDown(UINT flags, CPoint point);
    afx_msg void OnRButtonUp(UINT flags, CPoint point);
    afx_msg void OnMouseMove(UINT flags, CPoint point);
    afx_msg void OnMouseLeave();
    afx_msg void OnCaptureChanged(CWnd* newOwner);
    afx_msg BOOL OnSetCursor(CWnd* window, UINT hitTest, UINT message);
    afx_msg void OnKeyDown(UINT key, UINT repeatCount, UINT flags);
    afx_msg UINT OnGetDlgCode();
    afx_msg void OnClose();
    DECLARE_MESSAGE_MAP()

private:
    enum class Drag
    {
        None,
        Tool,   // 도구가 마우스를 쓰는 중
        Resize, // 캔버스 크기 조절점을 끄는 중
    };
    enum class Handle
    {
        None,
        Right,
        Bottom,
        Corner,
    };

    void BeginDrag(UINT flags, CPoint point, bool rightButton);
    void EndDrag(UINT flags, CPoint point, bool rightButton);
    PointerEvent MakeEvent(UINT flags, CPoint point) const;

    int Scale(int value) const; // 96 DPI 기준 길이를 현재 DPI에 맞춘다
    CSize ContentSize() const;
    void UpdateScrollBars();
    void ScrollTo(CPoint position);
    void HandleScroll(int bar, UINT code);

    CRect HandleRect(Handle handle) const;
    Handle HandleAt(CPoint point) const;

    void DrawCanvas(CDC& dc, const CRect& dirty) const;
    void DrawPixels(CDC& dc, const DibImage& image, CPoint position, const CRect& visible) const;
    void DrawGrid(CDC& dc, const CRect& visible) const;
    void DrawDefects(CDC& dc, const CRect& dirty) const;
    void DrawHandles(CDC& dc) const;

    PaintDocument& m_document;
    const DrawSettings& m_settings;
    CanvasListener& m_listener;
    std::unique_ptr<Tool> m_tool;

    double m_zoom = 1.0;
    CPoint m_scroll{ 0, 0 }; // 스크롤한 거리(화면 픽셀)
    bool m_showGrid = false;
    int m_wheelRemainder = 0;

    Drag m_drag = Drag::None;
    bool m_rightButton = false;
    Handle m_handle = Handle::None;
    CSize m_newSize{ 0, 0 }; // 크기 조절점을 끄는 동안의 새 캔버스 크기
    bool m_trackingLeave = false;

    const core::InspectionResult* m_inspection = nullptr;
    DibImage m_binaryImage; // 이진화 영상 보기를 켰을 때만 있다
    int m_highlighted = -1;

    CBitmap m_backBuffer; // 깜박임을 막기 위한 뒷면 버퍼
    CSize m_backBufferSize{ 0, 0 };
};
