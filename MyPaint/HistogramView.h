#pragma once

#include "core/Inspector.h"

// 검사 영역의 밝기 분포와 임계값을 그려 주는 컨트롤.
// 대화 상자 리소스의 정적 컨트롤 자리에 서브클래싱해서 쓴다.
class CHistogramView : public CStatic
{
public:
    void SetData(const core::InspectionResult& result, core::DefectPolarity polarity);

protected:
    afx_msg void OnPaint();
    afx_msg BOOL OnEraseBkgnd(CDC* dc);
    DECLARE_MESSAGE_MAP()

private:
    core::Histogram m_histogram{};
    int m_threshold = -1; // 음수면 임계값 선을 그리지 않는다
    core::DefectPolarity m_polarity = core::DefectPolarity::Dark;
};
