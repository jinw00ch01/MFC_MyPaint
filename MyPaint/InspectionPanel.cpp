#include "pch.h"
#include "InspectionPanel.h"

#ifdef _DEBUG
#define new DEBUG_NEW
#endif

namespace
{

enum Column
{
    kNumberColumn,
    kCenterColumn,
    kSizeColumn,
    kAreaColumn,
};

} // namespace

BEGIN_MESSAGE_MAP(CInspectionPanel, CDialog)
    ON_WM_SIZE()
    ON_WM_HSCROLL()
    ON_WM_CTLCOLOR()
    ON_BN_CLICKED(IDC_POLARITY_DARK, &CInspectionPanel::OnParamsChanged)
    ON_BN_CLICKED(IDC_POLARITY_BRIGHT, &CInspectionPanel::OnParamsChanged)
    ON_BN_CLICKED(IDC_AUTO_THRESHOLD, &CInspectionPanel::OnParamsChanged)
    ON_EN_CHANGE(IDC_MIN_CONTRAST, &CInspectionPanel::OnParamsChanged)
    ON_EN_CHANGE(IDC_MIN_AREA, &CInspectionPanel::OnParamsChanged)
    ON_EN_CHANGE(IDC_MAX_AREA, &CInspectionPanel::OnParamsChanged)
    ON_EN_CHANGE(IDC_ALLOWED_COUNT, &CInspectionPanel::OnParamsChanged)
    ON_EN_CHANGE(IDC_ALLOWED_AREA, &CInspectionPanel::OnParamsChanged)
    ON_BN_CLICKED(IDC_SHOW_BINARY, &CInspectionPanel::OnBinaryClicked)
    ON_BN_CLICKED(IDC_EXPORT_CSV, &CInspectionPanel::OnExportClicked)
    ON_NOTIFY(LVN_GETDISPINFO, IDC_DEFECT_LIST, &CInspectionPanel::OnGetDefectText)
    ON_NOTIFY(LVN_ITEMCHANGED, IDC_DEFECT_LIST, &CInspectionPanel::OnDefectListChanged)
    ON_MESSAGE(WM_DPICHANGED_AFTERPARENT, &CInspectionPanel::OnDpiChanged)
END_MESSAGE_MAP()

BOOL CInspectionPanel::Create(CWnd* parent)
{
    return CDialog::Create(IDD_INSPECTION, parent);
}

void CInspectionPanel::DoDataExchange(CDataExchange* pDX)
{
    CDialog::DoDataExchange(pDX);
    DDX_Control(pDX, IDC_HISTOGRAM, m_histogram);
    DDX_Control(pDX, IDC_THRESHOLD, m_threshold);
    DDX_Control(pDX, IDC_DEFECT_LIST, m_list);
}

BOOL CInspectionPanel::OnInitDialog()
{
    CDialog::OnInitDialog();

    CRect window;
    GetWindowRect(&window);
    m_width = window.Width();

    const core::InspectionParams defaults;
    CheckRadioButton(IDC_POLARITY_DARK, IDC_POLARITY_BRIGHT, IDC_POLARITY_DARK);
    CheckDlgButton(IDC_AUTO_THRESHOLD, defaults.autoThreshold ? BST_CHECKED : BST_UNCHECKED);
    m_threshold.SetRange(0, 255);
    m_threshold.SetPos(defaults.threshold);
    SetDlgItemInt(IDC_MIN_CONTRAST, defaults.minContrast);
    SetDlgItemInt(IDC_MIN_AREA, defaults.minArea);
    SetDlgItemInt(IDC_MAX_AREA, defaults.maxArea);
    SetDlgItemInt(IDC_ALLOWED_COUNT, defaults.allowedCount);
    SetDlgItemInt(IDC_ALLOWED_AREA, defaults.allowedArea);
    static_cast<CEdit*>(GetDlgItem(IDC_MIN_CONTRAST))->SetLimitText(3);
    for (const int id : { IDC_MIN_AREA, IDC_MAX_AREA, IDC_ALLOWED_COUNT, IDC_ALLOWED_AREA })
    {
        static_cast<CEdit*>(GetDlgItem(id))->SetLimitText(8);
    }

    m_list.SetExtendedStyle(LVS_EX_FULLROWSELECT | LVS_EX_GRIDLINES | LVS_EX_DOUBLEBUFFER);
    m_list.InsertColumn(kNumberColumn, L"번호", LVCFMT_LEFT);
    m_list.InsertColumn(kCenterColumn, L"중심 (x, y)", LVCFMT_RIGHT);
    m_list.InsertColumn(kSizeColumn, L"크기", LVCFMT_RIGHT);
    m_list.InsertColumn(kAreaColumn, L"면적", LVCFMT_RIGHT);

    UpdateFonts();
    Layout();
    m_updating = false;
    return TRUE;
}

// MFC는 포커스가 있는 창부터 부모 쪽으로 올라가며 이 함수를 부르고, TRUE를 받으면 멈춘다.
// CDialog의 처리는 키마다 TRUE를 돌려주어 주 대화 상자의 단축키를 막으므로 건너뛴다.
// Tab과 방향키는 주 대화 상자가 패널 안까지 처리한다(WS_EX_CONTROLPARENT).
BOOL CInspectionPanel::PreTranslateMessage(MSG* message)
{
    return CWnd::PreTranslateMessage(message);
}

core::InspectionParams CInspectionPanel::Params() const
{
    const auto number = [this](int id) { return static_cast<int>(GetDlgItemInt(id, nullptr, FALSE)); };

    core::InspectionParams params;
    params.polarity = IsDlgButtonChecked(IDC_POLARITY_BRIGHT) != 0 ? core::DefectPolarity::Bright
                                                                   : core::DefectPolarity::Dark;
    params.autoThreshold = IsDlgButtonChecked(IDC_AUTO_THRESHOLD) != 0;
    params.minContrast = number(IDC_MIN_CONTRAST);
    params.threshold = m_threshold.GetPos();
    params.minArea = number(IDC_MIN_AREA);
    params.maxArea = number(IDC_MAX_AREA);
    params.allowedCount = number(IDC_ALLOWED_COUNT);
    params.allowedArea = number(IDC_ALLOWED_AREA);
    return params;
}

bool CInspectionPanel::IsBinaryShown() const
{
    return IsDlgButtonChecked(IDC_SHOW_BINARY) != 0;
}

void CInspectionPanel::ToggleBinary()
{
    CheckDlgButton(IDC_SHOW_BINARY, IsBinaryShown() ? BST_UNCHECKED : BST_CHECKED);
    OnBinaryClicked();
}

void CInspectionPanel::ShowResult(const core::InspectionResult& result)
{
    m_updating = true;
    m_result = &result;

    m_histogram.SetData(result, Params().polarity);
    CString threshold(L"-");
    if (result.hasContrast)
    {
        m_threshold.SetPos(result.threshold); // Otsu가 고른 값을 슬라이더에도 보여 준다.
        threshold.Format(L"%d", result.threshold);
    }
    SetDlgItemText(IDC_THRESHOLD_VALUE, threshold);
    GetDlgItem(IDC_MIN_CONTRAST)->EnableWindow(IsDlgButtonChecked(IDC_AUTO_THRESHOLD) != 0);

    SetDlgItemText(IDC_VERDICT, !result.IsInspected() ? L"-" : result.isOk ? L"OK" : L"NG");
    GetDlgItem(IDC_VERDICT)->Invalidate();

    CString summary;
    if (!result.IsInspected())
    {
        summary = L"선택 영역이 그림 밖에 있어 검사하지 않았습니다.";
    }
    else if (!result.hasContrast)
    {
        summary = L"배경과 밝기가 뚜렷이 다른 부분이 없습니다.";
    }
    else
    {
        summary.Format(L"결함 %d개, 면적 합계 %lld px\n(면적 필터로 제외 %d개)", static_cast<int>(result.defects.size()),
            result.totalArea, result.candidateCount - static_cast<int>(result.defects.size()));
    }
    SetDlgItemText(IDC_SUMMARY, summary);

    CString area;
    area.Format(L"검사 영역: (%d, %d) %d × %d", result.roi.x, result.roi.y, result.roi.width, result.roi.height);
    SetDlgItemText(IDC_ROI, area);

    m_list.SetItemState(-1, 0, LVIS_SELECTED | LVIS_FOCUSED);
    m_list.SetItemCountEx(static_cast<int>(result.defects.size()), 0);
    m_updating = false;
}

// 목록은 화면에 보이는 줄의 글만 물어보는 가상 목록이다. 결함이 수만 개여도 느려지지 않는다.
void CInspectionPanel::OnGetDefectText(NMHDR* header, LRESULT* result)
{
    *result = 0;
    LVITEM& item = reinterpret_cast<NMLVDISPINFO*>(header)->item;
    if ((item.mask & LVIF_TEXT) == 0 || m_result == nullptr
        || item.iItem >= static_cast<int>(m_result->defects.size()))
    {
        return;
    }

    const core::Blob& defect = m_result->defects[item.iItem];
    CString text;
    switch (item.iSubItem)
    {
    case kNumberColumn:
        text.Format(L"%d", item.iItem + 1);
        break;
    case kCenterColumn:
        text.Format(L"%.1f, %.1f", defect.centerX, defect.centerY);
        break;
    case kSizeColumn:
        text.Format(L"%d × %d", defect.box.width, defect.box.height);
        break;
    case kAreaColumn:
        text.Format(L"%d", defect.area);
        break;
    default:
        break;
    }
    wcsncpy_s(item.pszText, item.cchTextMax, text, _TRUNCATE);
}

// ---------------------------------------------------------------- 알림 처리

void CInspectionPanel::OnParamsChanged()
{
    if (!m_updating && onParamsChanged)
    {
        onParamsChanged();
    }
}

void CInspectionPanel::OnHScroll(UINT code, UINT position, CScrollBar* bar)
{
    // 슬라이더를 직접 움직이면 수동 임계값으로 바꾼다.
    if (bar != nullptr && bar->GetSafeHwnd() == m_threshold.GetSafeHwnd() && code != TB_ENDTRACK)
    {
        CheckDlgButton(IDC_AUTO_THRESHOLD, BST_UNCHECKED);
        OnParamsChanged();
    }
    CDialog::OnHScroll(code, position, bar);
}

void CInspectionPanel::OnBinaryClicked()
{
    if (onShowBinaryChanged)
    {
        onShowBinaryChanged();
    }
}

void CInspectionPanel::OnExportClicked()
{
    if (onExportRequested)
    {
        onExportRequested();
    }
}

void CInspectionPanel::OnDefectListChanged(NMHDR* header, LRESULT* result)
{
    const auto* change = reinterpret_cast<const NMLISTVIEW*>(header);
    const bool selectionChanged = ((change->uNewState ^ change->uOldState) & LVIS_SELECTED) != 0;
    if (!m_updating && selectionChanged && onDefectSelected)
    {
        onDefectSelected(m_list.GetNextItem(-1, LVNI_SELECTED));
    }
    *result = 0;
}

HBRUSH CInspectionPanel::OnCtlColor(CDC* dc, CWnd* control, UINT type)
{
    if (control->GetDlgCtrlID() == IDC_VERDICT)
    {
        dc->SetTextColor(RGB(255, 255, 255));
        dc->SetBkMode(TRANSPARENT);
        if (m_result == nullptr || !m_result->IsInspected())
        {
            return m_noVerdictBrush;
        }
        return m_result->isOk ? m_okBrush : m_ngBrush;
    }
    return CDialog::OnCtlColor(dc, control, type);
}

// ---------------------------------------------------------------- 배치

void CInspectionPanel::OnSize(UINT type, int width, int height)
{
    CDialog::OnSize(type, width, height);
    Layout();
}

void CInspectionPanel::Layout()
{
    if (m_list.GetSafeHwnd() == nullptr)
    {
        return;
    }
    // 창 높이가 바뀌면 목록만 늘이거나 줄이고, 내보내기 단추는 맨 아래에 붙인다.
    CRect client;
    GetClientRect(&client);
    CRect button;
    GetDlgItem(IDC_EXPORT_CSV)->GetWindowRect(&button);
    ScreenToClient(&button);
    CRect list;
    m_list.GetWindowRect(&list);
    ScreenToClient(&list);

    const int margin = list.left;
    button.MoveToY(std::max<int>(list.top, client.bottom - margin - button.Height()));
    list.bottom = std::max<int>(list.top, button.top - margin);
    m_list.MoveWindow(&list);
    GetDlgItem(IDC_EXPORT_CSV)->MoveWindow(&button);
    SetListColumns();
}

void CInspectionPanel::SetListColumns()
{
    CRect client;
    m_list.GetClientRect(&client);
    const int width = client.Width() - ::GetSystemMetricsForDpi(SM_CXVSCROLL, ::GetDpiForWindow(m_hWnd));
    m_list.SetColumnWidth(kNumberColumn, width * 14 / 100);
    m_list.SetColumnWidth(kCenterColumn, width * 40 / 100);
    m_list.SetColumnWidth(kSizeColumn, width * 27 / 100);
    m_list.SetColumnWidth(kAreaColumn, width * 19 / 100);
}

void CInspectionPanel::UpdateFonts()
{
    LOGFONT description{};
    GetFont()->GetLogFont(&description);
    description.lfHeight = description.lfHeight * 2;
    description.lfWeight = FW_BOLD;
    m_verdictFont.DeleteObject();
    m_verdictFont.CreateFontIndirect(&description);
    GetDlgItem(IDC_VERDICT)->SetFont(&m_verdictFont);
}

LRESULT CInspectionPanel::OnDpiChanged(WPARAM /*wParam*/, LPARAM /*lParam*/)
{
    const LRESULT result = Default(); // 컨트롤의 크기와 글꼴은 대화 상자 관리자가 바꾼다.
    CRect window;
    GetWindowRect(&window);
    m_width = window.Width();
    UpdateFonts();
    Layout();
    return result;
}
