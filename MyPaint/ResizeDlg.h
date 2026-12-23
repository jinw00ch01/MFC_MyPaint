#pragma once

#include "Resource.h"

// 그림 크기 조정과 캔버스 크기 변경에 함께 쓰는 대화 상자.
class CResizeDlg : public CDialog
{
public:
    enum class Mode
    {
        ScaleImage,   // 그림을 늘이거나 줄인다
        ResizeCanvas, // 그림은 그대로 두고 캔버스만 넓히거나 자른다
    };

    CResizeDlg(CSize currentSize, Mode mode, CWnd* parent);

    CSize NewSize() const { return m_size; }
    Mode SelectedMode() const { return m_mode; }

protected:
    BOOL OnInitDialog() override;
    void OnOK() override;

    afx_msg void OnWidthChanged();
    afx_msg void OnHeightChanged();
    afx_msg void OnKeepRatioClicked();
    DECLARE_MESSAGE_MAP()

private:
    void FollowRatio(int changedId, int otherId, int changedOriginal, int otherOriginal);

    const CSize m_originalSize;
    CSize m_size;
    Mode m_mode;
    bool m_updating = false; // 코드가 입력 칸을 바꾸는 동안 알림을 무시한다
};
