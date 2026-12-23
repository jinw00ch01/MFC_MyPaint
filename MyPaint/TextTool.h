#pragma once

#include "Tool.h"

#include <functional>

class DibImage;

// 캔버스 위에 띄우는 글 입력 상자.
// 보통의 CEdit이므로 한글 조합, 커서 이동, 복사와 붙여넣기를 Windows가 처리해 준다.
class CTextBox : public CEdit
{
public:
    std::function<void()> onTextChanged;

    void SetTextColor(COLORREF color);
    void CompleteComposition(); // 조합 중인 한글을 확정해 글에 넣는다

protected:
    afx_msg HBRUSH CtlColor(CDC* dc, UINT type);
    afx_msg void OnTextChanged();
    DECLARE_MESSAGE_MAP()

private:
    COLORREF m_textColor = RGB(0, 0, 0);
    COLORREF m_backColor = RGB(255, 255, 255);
    CBrush m_backBrush;
};

// 끌어서 글 상자를 만들고 입력한다. 상자 밖을 누르거나 다른 도구를 고르면 그림에 새겨진다.
class TextTool : public Tool
{
public:
    explicit TextTool(CCanvasView& canvas);
    ~TextTool() override;

    void OnPress(const PointerEvent& e) override;
    void OnDrag(const PointerEvent& e) override;
    void OnRelease(const PointerEvent& e) override;
    void Cancel() override;
    void Finish() override;
    void OnViewChanged() override;
    void OnSettingsChanged() override;
    void DrawOverlay(CDC& dc) const override;
    HCURSOR Cursor(CPoint imagePoint) const override;

private:
    bool IsEditing() const { return m_textBox.GetSafeHwnd() != nullptr; }
    void OpenTextBox();
    void CloseTextBox();
    void UpdateTextBox();   // 글꼴, 색, 위치를 현재 설정과 배율에 맞춘다
    void GrowToFitText();
    void DrawTo(DibImage& image) const; // 입력한 글을 그림에 새긴다
    LOGFONT FontAt(double zoom) const;
    int LineHeight() const; // 그림 픽셀 단위

    bool m_dragging = false;
    CPoint m_start;
    CRect m_frame{ 0, 0, 0, 0 }; // 글 상자의 위치(그림 좌표)
    CTextBox m_textBox;
    CFont m_textBoxFont;
};
