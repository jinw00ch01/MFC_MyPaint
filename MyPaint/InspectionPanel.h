#pragma once

#include "HistogramView.h"
#include "Resource.h"
#include "core/Inspector.h"

#include <functional>

// 비전 검사 조건을 입력받고 결과를 보여 주는 패널. 검사 계산은 하지 않는다.
class CInspectionPanel : public CDialog
{
public:
    std::function<void()> onParamsChanged;     // 검사 조건이 바뀜: 다시 검사해야 한다
    std::function<void()> onShowBinaryChanged; // 이진화 영상 보기를 켜거나 끔
    std::function<void(int index)> onDefectSelected;
    std::function<void()> onExportRequested;

    BOOL Create(CWnd* parent);
    int PreferredWidth() const { return m_width; }

    core::InspectionParams Params() const;
    bool IsBinaryShown() const;
    void ToggleBinary();
    void ShowResult(const core::InspectionResult& result); // result는 다음 호출 때까지 살아 있어야 한다

protected:
    void DoDataExchange(CDataExchange* pDX) override;
    BOOL OnInitDialog() override;
    BOOL PreTranslateMessage(MSG* message) override;
    void OnOK() override {}     // Enter와 Esc로 패널이 닫히지 않게 한다
    void OnCancel() override {}

    afx_msg void OnSize(UINT type, int width, int height);
    afx_msg void OnHScroll(UINT code, UINT position, CScrollBar* bar);
    afx_msg HBRUSH OnCtlColor(CDC* dc, CWnd* control, UINT type);
    afx_msg void OnParamsChanged();
    afx_msg void OnBinaryClicked();
    afx_msg void OnExportClicked();
    afx_msg void OnGetDefectText(NMHDR* header, LRESULT* result);
    afx_msg void OnDefectListChanged(NMHDR* header, LRESULT* result);
    afx_msg LRESULT OnDpiChanged(WPARAM wParam, LPARAM lParam);
    DECLARE_MESSAGE_MAP()

private:
    void Layout();
    void UpdateFonts();
    void SetListColumns();

    CHistogramView m_histogram;
    CSliderCtrl m_threshold;
    CListCtrl m_list;
    CFont m_verdictFont;
    const core::InspectionResult* m_result = nullptr;
    CBrush m_okBrush{ RGB(16, 137, 62) };
    CBrush m_ngBrush{ RGB(209, 17, 35) };
    CBrush m_noVerdictBrush{ RGB(120, 130, 145) };

    int m_width = 0;       // 리소스에 정한 너비를 현재 DPI의 픽셀로 바꾼 값
    bool m_updating = true; // 코드가 컨트롤을 바꾸는 동안 알림을 무시한다
};
