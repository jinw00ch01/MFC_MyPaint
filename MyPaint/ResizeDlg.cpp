#include "pch.h"
#include "ResizeDlg.h"

#include "DibImage.h"

#ifdef _DEBUG
#define new DEBUG_NEW
#endif

BEGIN_MESSAGE_MAP(CResizeDlg, CDialog)
    ON_EN_CHANGE(IDC_NEW_WIDTH, &CResizeDlg::OnWidthChanged)
    ON_EN_CHANGE(IDC_NEW_HEIGHT, &CResizeDlg::OnHeightChanged)
    ON_BN_CLICKED(IDC_KEEP_RATIO, &CResizeDlg::OnKeepRatioClicked)
END_MESSAGE_MAP()

CResizeDlg::CResizeDlg(CSize currentSize, Mode mode, CWnd* parent)
    : CDialog(IDD_RESIZE, parent), m_originalSize(currentSize), m_size(currentSize), m_mode(mode)
{
}

BOOL CResizeDlg::OnInitDialog()
{
    CDialog::OnInitDialog();

    CString current;
    current.Format(L"현재 크기: %d × %d 픽셀", m_originalSize.cx, m_originalSize.cy);
    SetDlgItemText(IDC_CURRENT_SIZE, current);

    m_updating = true;
    SetDlgItemInt(IDC_NEW_WIDTH, m_originalSize.cx, FALSE);
    SetDlgItemInt(IDC_NEW_HEIGHT, m_originalSize.cy, FALSE);
    m_updating = false;

    const bool scale = m_mode == Mode::ScaleImage;
    CheckRadioButton(IDC_MODE_SCALE, IDC_MODE_CANVAS, scale ? IDC_MODE_SCALE : IDC_MODE_CANVAS);
    CheckDlgButton(IDC_KEEP_RATIO, scale ? BST_CHECKED : BST_UNCHECKED);

    auto* width = static_cast<CEdit*>(GetDlgItem(IDC_NEW_WIDTH));
    width->SetFocus();
    width->SetSel(0, -1);
    return FALSE; // 포커스를 직접 옮겼다.
}

void CResizeDlg::OnOK()
{
    const UINT width = GetDlgItemInt(IDC_NEW_WIDTH, nullptr, FALSE);
    const UINT height = GetDlgItemInt(IDC_NEW_HEIGHT, nullptr, FALSE);
    if (!DibImage::IsValidSize(width, height))
    {
        CString message;
        message.Format(L"한 변은 1~%d픽셀, 전체는 %lld만 픽셀 이하로 입력해 주세요.", DibImage::kMaxSide,
            DibImage::kMaxPixels / 10000);
        MessageBox(message, L"크기 조정", MB_ICONWARNING);
        return;
    }
    m_size = CSize(static_cast<int>(width), static_cast<int>(height));
    m_mode = IsDlgButtonChecked(IDC_MODE_SCALE) != 0 ? Mode::ScaleImage : Mode::ResizeCanvas;
    CDialog::OnOK();
}

void CResizeDlg::OnWidthChanged()
{
    FollowRatio(IDC_NEW_WIDTH, IDC_NEW_HEIGHT, m_originalSize.cx, m_originalSize.cy);
}

void CResizeDlg::OnHeightChanged()
{
    FollowRatio(IDC_NEW_HEIGHT, IDC_NEW_WIDTH, m_originalSize.cy, m_originalSize.cx);
}

void CResizeDlg::OnKeepRatioClicked()
{
    OnWidthChanged();
}

void CResizeDlg::FollowRatio(int changedId, int otherId, int changedOriginal, int otherOriginal)
{
    if (m_updating || IsDlgButtonChecked(IDC_KEEP_RATIO) == 0)
    {
        return;
    }
    const UINT value = GetDlgItemInt(changedId, nullptr, FALSE);
    if (value > 0 && value <= static_cast<UINT>(DibImage::kMaxSide))
    {
        m_updating = true;
        const int other = ::MulDiv(static_cast<int>(value), otherOriginal, changedOriginal);
        SetDlgItemInt(otherId, static_cast<UINT>(std::max(1, other)), FALSE);
        m_updating = false;
    }
}
