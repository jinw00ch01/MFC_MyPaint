#pragma once

#include <functional>

// 색 1, 색 2와 팔레트를 보여 주는 컨트롤.
//  - 색 1이나 색 2 상자를 누르면 그 상자가 바꿀 대상이 된다.
//  - 팔레트를 왼쪽 단추로 누르면 대상 색이, 오른쪽 단추로 누르면 색 2가 바뀐다.
class CColorPanel : public CWnd
{
public:
    std::function<void(bool isColor2, COLORREF color)> onColorChosen;
    std::function<void()> onEditRequested; // 색 상자를 두 번 눌렀을 때

    BOOL Create(CWnd* parent, UINT id);
    CSize PreferredSize() const;

    void SetColors(COLORREF color1, COLORREF color2);
    bool IsColor2Active() const { return m_color2Active; }

protected:
    afx_msg void OnPaint();
    afx_msg BOOL OnEraseBkgnd(CDC* dc);
    afx_msg void OnLButtonDown(UINT flags, CPoint point);
    afx_msg void OnLButtonDblClk(UINT flags, CPoint point);
    afx_msg void OnRButtonDown(UINT flags, CPoint point);
    DECLARE_MESSAGE_MAP()

private:
    int Scale(int value) const;
    CRect SlotRect(bool color2) const;
    CRect SwatchRect(int index) const;
    int SwatchAt(CPoint point) const; // 없으면 -1

    COLORREF m_color1 = RGB(0, 0, 0);
    COLORREF m_color2 = RGB(255, 255, 255);
    bool m_color2Active = false;
};
