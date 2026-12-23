#include "pch.h"
#include "MyPaintDlg.h"

#include "MyPaint.h"

#ifdef _DEBUG
#define new DEBUG_NEW
#endif

namespace
{

constexpr int kMaxLineWidth = 50;

// 상태 표시줄의 칸
enum Pane
{
    kHintPane,
    kPointerPane,
    kSelectionPane,
    kSizePane,
    kZoomPane,
    kPaneCount,
};

constexpr ToolButton kCommandButtons[]{
    { ID_FILE_NEW, Icon::New, L"새로 만들기 (Ctrl+N)" },
    { ID_FILE_OPEN, Icon::Open, L"열기 (Ctrl+O)" },
    { ID_FILE_SAVE, Icon::Save, L"저장 (Ctrl+S)" },
    {},
    { ID_EDIT_UNDO, Icon::Undo, L"실행 취소 (Ctrl+Z)" },
    { ID_EDIT_REDO, Icon::Redo, L"다시 실행 (Ctrl+Y)" },
    {},
    { ID_EDIT_CUT, Icon::Cut, L"잘라내기 (Ctrl+X)" },
    { ID_EDIT_COPY, Icon::Copy, L"복사 (Ctrl+C)" },
    { ID_EDIT_PASTE, Icon::Paste, L"붙여넣기 (Ctrl+V)" },
    { ID_IMAGE_CROP, Icon::Crop, L"선택 영역만 남기고 자르기 (Ctrl+Shift+X)" },
    {},
    { ID_IMAGE_ROTATE_LEFT, Icon::RotateLeft, L"왼쪽으로 90도 회전" },
    { ID_IMAGE_ROTATE_RIGHT, Icon::RotateRight, L"오른쪽으로 90도 회전" },
    { ID_IMAGE_FLIP_HORIZONTAL, Icon::FlipHorizontal, L"좌우 대칭" },
    { ID_IMAGE_FLIP_VERTICAL, Icon::FlipVertical, L"상하 대칭" },
    {},
    { ID_VIEW_ZOOM_OUT, Icon::ZoomOut, L"축소 (Ctrl+PgDn)" },
    { ID_VIEW_ZOOM_IN, Icon::ZoomIn, L"확대 (Ctrl+PgUp)" },
    {},
    { ID_INSPECT_MODE, Icon::Inspect, L"비전 검사 모드 (F5)", BTNS_CHECK },
};

constexpr ToolButton kToolButtons[]{
    { ID_TOOL_SELECT, Icon::Select, L"선택", BTNS_CHECKGROUP },
    { ID_TOOL_TEXT, Icon::Text, L"텍스트", BTNS_CHECKGROUP },
    { ID_TOOL_PENCIL, Icon::Pencil, L"연필", BTNS_CHECKGROUP },
    { ID_TOOL_BRUSH, Icon::Brush, L"브러시", BTNS_CHECKGROUP },
    { ID_TOOL_ERASER, Icon::Eraser, L"지우개", BTNS_CHECKGROUP },
    { ID_TOOL_FILL, Icon::Fill, L"채우기", BTNS_CHECKGROUP },
    { ID_TOOL_PICKER, Icon::Picker, L"스포이트", BTNS_CHECKGROUP },
    { ID_TOOL_ZOOM, Icon::Magnifier, L"돋보기", BTNS_CHECKGROUP },
    { ID_TOOL_LINE, Icon::Line, L"선", BTNS_CHECKGROUP },
    { ID_TOOL_RECTANGLE, Icon::Rectangle, L"사각형", BTNS_CHECKGROUP },
    { ID_TOOL_ROUND_RECT, Icon::RoundRect, L"둥근 사각형", BTNS_CHECKGROUP },
    { ID_TOOL_ELLIPSE, Icon::Ellipse, L"타원", BTNS_CHECKGROUP },
    { ID_TOOL_TRIANGLE, Icon::Triangle, L"삼각형", BTNS_CHECKGROUP },
};

// 도구마다 상태 표시줄에 보여 줄 짧은 사용법 (ToolType 순서)
const wchar_t* const kToolHints[]{
    L"선택: 끌어서 고르고, 안쪽을 끌면 이동 (Ctrl: 복사)",
    L"연필: 끌어서 그리기 (오른쪽 단추: 색 2)",
    L"브러시: 부드러운 선 그리기 (오른쪽 단추: 색 2)",
    L"지우개: 색 2로 지우기",
    L"채우기: 이어진 같은 색 영역 채우기 (오른쪽 단추: 색 2)",
    L"스포이트: 왼쪽 단추는 색 1, 오른쪽 단추는 색 2로 가져오기",
    L"텍스트: 끌어서 상자 만들기, 바깥을 누르면 확정, Esc는 취소",
    L"돋보기: 왼쪽 단추로 확대, 오른쪽 단추로 축소",
    L"선: 끌어서 그리기 (Shift: 수평, 수직, 45도)",
    L"사각형: 끌어서 그리기 (Shift: 정사각형)",
    L"둥근 사각형: 끌어서 그리기 (Shift: 가로세로 같게)",
    L"타원: 끌어서 그리기 (Shift: 원)",
    L"삼각형: 끌어서 그리기 (Shift: 가로세로 같게)",
};
static_assert(std::size(kToolHints) == static_cast<size_t>(ToolType::Count), "도구마다 사용법이 하나씩 있어야 한다");
static_assert(ID_TOOL_TRIANGLE - ID_TOOL_SELECT + 1 == static_cast<int>(ToolType::Count),
    "명령 번호와 ToolType의 순서와 개수가 같아야 한다");

} // namespace

BEGIN_MESSAGE_MAP(CMyPaintDlg, CDialog)
    ON_WM_CLOSE()
    ON_WM_QUERYENDSESSION()
    ON_WM_SIZE()
    ON_WM_GETMINMAXINFO()
    ON_WM_HSCROLL()
    ON_WM_DROPFILES()
    ON_MESSAGE(WM_DPICHANGED, &CMyPaintDlg::OnDpiChanged)

    ON_COMMAND(ID_FILE_NEW, &CMyPaintDlg::OnFileNew)
    ON_COMMAND(ID_FILE_OPEN, &CMyPaintDlg::OnFileOpen)
    ON_COMMAND(ID_FILE_SAVE, &CMyPaintDlg::OnFileSave)
    ON_COMMAND(ID_FILE_SAVE_AS, &CMyPaintDlg::OnFileSaveAs)
    ON_COMMAND(ID_APP_EXIT, &CMyPaintDlg::OnAppExit)

    ON_COMMAND(ID_EDIT_UNDO, &CMyPaintDlg::OnEditUndo)
    ON_COMMAND(ID_EDIT_REDO, &CMyPaintDlg::OnEditRedo)
    ON_COMMAND(ID_EDIT_CUT, &CMyPaintDlg::OnEditCut)
    ON_COMMAND(ID_EDIT_COPY, &CMyPaintDlg::OnEditCopy)
    ON_COMMAND(ID_EDIT_PASTE, &CMyPaintDlg::OnEditPaste)
    ON_COMMAND(ID_EDIT_CLEAR, &CMyPaintDlg::OnEditClear)
    ON_COMMAND(ID_EDIT_SELECT_ALL, &CMyPaintDlg::OnEditSelectAll)
    ON_COMMAND(ID_EDIT_DESELECT, &CMyPaintDlg::OnEditDeselect)

    ON_COMMAND(ID_VIEW_ZOOM_IN, &CMyPaintDlg::OnViewZoomIn)
    ON_COMMAND(ID_VIEW_ZOOM_OUT, &CMyPaintDlg::OnViewZoomOut)
    ON_COMMAND(ID_VIEW_ZOOM_100, &CMyPaintDlg::OnViewZoom100)
    ON_COMMAND(ID_VIEW_ZOOM_FIT, &CMyPaintDlg::OnViewZoomFit)
    ON_COMMAND(ID_VIEW_GRID, &CMyPaintDlg::OnViewGrid)

    ON_COMMAND(ID_IMAGE_CROP, &CMyPaintDlg::OnImageCrop)
    ON_COMMAND(ID_IMAGE_SCALE, &CMyPaintDlg::OnImageScale)
    ON_COMMAND(ID_IMAGE_CANVAS_SIZE, &CMyPaintDlg::OnImageCanvasSize)
    ON_COMMAND_RANGE(ID_IMAGE_ROTATE_RIGHT, ID_IMAGE_FLIP_VERTICAL, &CMyPaintDlg::OnImageTransform)
    ON_COMMAND(ID_IMAGE_CLEAR, &CMyPaintDlg::OnImageClear)

    ON_COMMAND_RANGE(ID_TOOL_SELECT, ID_TOOL_TRIANGLE, &CMyPaintDlg::OnSelectTool)
    ON_COMMAND(ID_WIDTH_INCREASE, &CMyPaintDlg::OnWidthIncrease)
    ON_COMMAND(ID_WIDTH_DECREASE, &CMyPaintDlg::OnWidthDecrease)
    ON_COMMAND_RANGE(IDC_OUTLINE, IDC_FILL, &CMyPaintDlg::OnShapeStyleClicked)
    ON_BN_CLICKED(IDC_FONT, &CMyPaintDlg::OnFontClicked)
    ON_BN_CLICKED(IDC_EDIT_COLOR, &CMyPaintDlg::OnEditColorClicked)

    ON_COMMAND(ID_INSPECT_MODE, &CMyPaintDlg::OnInspectMode)
    ON_COMMAND(ID_INSPECT_BINARY, &CMyPaintDlg::OnInspectBinary)
    ON_COMMAND(ID_INSPECT_EXPORT, &CMyPaintDlg::OnInspectExport)
    ON_BN_CLICKED(IDC_EXPORT_CSV, &CMyPaintDlg::OnInspectExport) // 패널의 단추를 Enter로 누르면 패널이 아니라 여기로 온다
    ON_COMMAND(ID_HELP_USAGE, &CMyPaintDlg::OnHelpUsage)
END_MESSAGE_MAP()

CMyPaintDlg::CMyPaintDlg(CWnd* pParent)
    : CDialog(IDD_MYPAINT_DIALOG, pParent), m_canvas(m_document, m_settings, *this)
{
    m_hIcon = AfxGetApp()->LoadIcon(IDI_MYPAINT);

    wcscpy_s(m_settings.font.lfFaceName, L"맑은 고딕");
    m_settings.font.lfHeight = -24; // 그림 픽셀 단위. 96 DPI에서 18pt
    m_settings.font.lfWeight = FW_NORMAL;
    m_settings.font.lfCharSet = DEFAULT_CHARSET;
}

void CMyPaintDlg::DoDataExchange(CDataExchange* pDX)
{
    CDialog::DoDataExchange(pDX);
    DDX_Control(pDX, IDC_WIDTH, m_widthSlider);
}

int CMyPaintDlg::Scale(int value) const
{
    return ::MulDiv(value, static_cast<int>(::GetDpiForWindow(GetSafeHwnd())), 96);
}

// ---------------------------------------------------------------- 만들기와 배치

BOOL CMyPaintDlg::OnInitDialog()
{
    CDialog::OnInitDialog();
    SetIcon(m_hIcon, TRUE);
    SetIcon(m_hIcon, FALSE);
    m_accelerators = ::LoadAccelerators(AfxGetResourceHandle(), MAKEINTRESOURCE(IDR_ACCELERATOR));

    CreateControls();

    // 작업 영역보다 커지지 않는 선에서 넉넉한 크기로 시작한다.
    MONITORINFO monitor{ sizeof(monitor) };
    ::GetMonitorInfo(::MonitorFromWindow(m_hWnd, MONITOR_DEFAULTTONEAREST), &monitor);
    const CRect work(monitor.rcWork);
    const int width = std::min(Scale(1240), work.Width() * 9 / 10);
    const int height = std::min(Scale(800), work.Height() * 19 / 20);
    SetWindowPos(nullptr, work.left + (work.Width() - width) / 2, work.top + (work.Height() - height) / 2, width, height,
        SWP_NOZORDER);

    SetTool(ToolType::Pencil);
    SetWidth(m_settings.width);
    CheckDlgButton(IDC_OUTLINE, m_settings.outline ? BST_CHECKED : BST_UNCHECKED);
    CheckDlgButton(IDC_FILL, m_settings.fill ? BST_CHECKED : BST_UNCHECKED);
    Layout();
    if (!m_startupFile.IsEmpty())
    {
        OpenFile(m_startupFile);
    }
    m_canvas.NotifyChanged();
    m_canvas.SetFocus();
    return FALSE; // 포커스를 캔버스에 직접 두었다.
}

void CMyPaintDlg::CreateControls()
{
    m_commandBar.Create(this, IDC_COMMAND_BAR, kCommandButtons, static_cast<int>(std::size(kCommandButtons)), false);
    m_toolBox.Create(this, IDC_TOOL_BOX, kToolButtons, static_cast<int>(std::size(kToolButtons)), true);
    m_canvas.Create(this, IDC_CANVAS);
    m_statusBar.Create(WS_CHILD | WS_VISIBLE | CCS_BOTTOM | SBARS_SIZEGRIP, CRect(0, 0, 0, 0), this, IDC_STATUS_BAR);
    m_statusBar.SetFont(GetFont());
    m_widthSlider.SetRange(1, kMaxLineWidth);

    m_colorPanel.Create(this, IDC_COLOR_PANEL);
    m_colorPanel.SetColors(m_settings.color1, m_settings.color2);
    m_colorPanel.onColorChosen = [this](bool isColor2, COLORREF color) { SetColor(isColor2, color); };
    m_colorPanel.onEditRequested = [this] { OnEditColorClicked(); };

    m_inspectionPanel.Create(this);
    m_inspectionPanel.onParamsChanged = [this] { UpdateInspection(); };
    m_inspectionPanel.onShowBinaryChanged = [this]
    {
        m_canvas.ShowBinary(m_inspectionPanel.IsBinaryShown());
        UpdateCommands();
    };
    m_inspectionPanel.onDefectSelected = [this](int index) { m_canvas.HighlightDefect(index); };
    m_inspectionPanel.onExportRequested = [this] { OnInspectExport(); };
}

void CMyPaintDlg::Layout()
{
    if (m_inspectionPanel.GetSafeHwnd() == nullptr)
    {
        return; // 컨트롤을 만들기 전에 온 WM_SIZE
    }
    CRect area;
    GetClientRect(&area);
    const int gap = Scale(6);

    // 아래: 상태 표시줄
    m_statusBar.SendMessage(WM_SIZE); // 스스로 창 아래에 맞춰 붙는다.
    CRect status;
    m_statusBar.GetWindowRect(&status);
    area.bottom -= status.Height();
    int edges[kPaneCount]{};
    int right = area.right;
    const int paneWidths[kPaneCount]{ 0, Scale(110), Scale(130), Scale(130), Scale(80) };
    for (int pane = kPaneCount - 1; pane >= 0; --pane)
    {
        edges[pane] = right;
        right -= paneWidths[pane];
    }
    m_statusBar.SetParts(kPaneCount, edges);

    // 첫째 줄: 명령 도구 모음
    const CSize commands = m_commandBar.PreferredSize();
    m_commandBar.MoveWindow(gap, Scale(3), commands.cx, commands.cy);
    area.top += commands.cy + Scale(6);

    // 둘째 줄: 굵기, 도형 모양, 글꼴, 색. 크기는 리소스에 정한 대로 두고 위치만 잡는다.
    const CSize colors = m_colorPanel.PreferredSize();
    const int rowHeight = colors.cy;
    int x = gap;
    const auto place = [&](int id, int spaceAfter)
    {
        CWnd* control = GetDlgItem(id);
        CRect rc;
        control->GetWindowRect(&rc);
        control->SetWindowPos(nullptr, x, area.top + (rowHeight - rc.Height()) / 2, 0, 0, SWP_NOSIZE | SWP_NOZORDER);
        x += rc.Width() + spaceAfter;
    };
    place(IDC_WIDTH_LABEL, 0);
    place(IDC_WIDTH, 0);
    place(IDC_WIDTH_VALUE, gap);
    place(IDC_OUTLINE, 0);
    place(IDC_FILL, gap);
    place(IDC_FONT, 2 * gap);
    m_colorPanel.MoveWindow(x, area.top, colors.cx, colors.cy);
    x += colors.cx + gap;
    place(IDC_EDIT_COLOR, 0);
    area.top += rowHeight + gap;

    // 왼쪽: 도구 상자
    const CSize tools = m_toolBox.PreferredSize();
    m_toolBox.MoveWindow(gap, area.top, tools.cx, tools.cy);
    area.left += tools.cx + 2 * gap;

    // 오른쪽: 검사 패널(켰을 때만)
    if (m_inspecting)
    {
        const int panelWidth = m_inspectionPanel.PreferredWidth();
        area.right -= panelWidth;
        m_inspectionPanel.MoveWindow(area.right, area.top, panelWidth, area.Height());
    }

    // 남은 자리: 캔버스
    m_canvas.MoveWindow(&area);
    Invalidate();
}

void CMyPaintDlg::OnSize(UINT type, int width, int height)
{
    CDialog::OnSize(type, width, height);
    if (type != SIZE_MINIMIZED)
    {
        Layout();
    }
}

void CMyPaintDlg::OnGetMinMaxInfo(MINMAXINFO* info)
{
    CDialog::OnGetMinMaxInfo(info);
    info->ptMinTrackSize.x = Scale(860);
    info->ptMinTrackSize.y = Scale(620);
}

LRESULT CMyPaintDlg::OnDpiChanged(WPARAM /*wParam*/, LPARAM /*lParam*/)
{
    // 창과 리소스 컨트롤의 크기, 글꼴은 대화 상자 관리자가 바꾸고, 나머지는 여기서 맞춘다.
    const LRESULT result = Default();
    m_commandBar.UpdateDpi();
    m_toolBox.UpdateDpi();
    m_statusBar.SetFont(GetFont());
    Layout();
    return result;
}

// ---------------------------------------------------------------- 상태 표시

void CMyPaintDlg::UpdateTitle()
{
    CString title;
    title.Format(L"%s%s - MyPaint", m_document.IsModified() ? L"*" : L"", DisplayName().GetString());
    CString current;
    GetWindowText(current);
    if (title != current)
    {
        SetWindowText(title);
    }
}

void CMyPaintDlg::UpdateCommands()
{
    CMenu* menu = GetMenu();
    const auto enable = [&](UINT id, bool enabled)
    {
        menu->EnableMenuItem(id, MF_BYCOMMAND | (enabled ? MF_ENABLED : MF_GRAYED));
        m_commandBar.EnableButton(static_cast<int>(id), enabled);
    };
    const auto check = [&](UINT id, bool checked)
    {
        menu->CheckMenuItem(id, MF_BYCOMMAND | (checked ? MF_CHECKED : MF_UNCHECKED));
        m_commandBar.CheckButton(static_cast<int>(id), checked);
    };

    enable(ID_EDIT_UNDO, m_document.CanUndo());
    enable(ID_EDIT_REDO, m_document.CanRedo());
    for (const UINT id : { ID_EDIT_CUT, ID_EDIT_COPY, ID_EDIT_CLEAR, ID_EDIT_DESELECT, ID_IMAGE_CROP })
    {
        enable(id, m_document.HasSelection());
    }
    check(ID_VIEW_GRID, m_canvas.IsGridVisible());

    check(ID_INSPECT_MODE, m_inspecting);
    enable(ID_INSPECT_BINARY, m_inspecting);
    enable(ID_INSPECT_EXPORT, m_inspecting);
    check(ID_INSPECT_BINARY, m_inspecting && m_inspectionPanel.IsBinaryShown());

    const UINT tool = ID_TOOL_SELECT + static_cast<UINT>(m_tool);
    menu->CheckMenuRadioItem(ID_TOOL_SELECT, ID_TOOL_TRIANGLE, tool, MF_BYCOMMAND);
    m_toolBox.CheckButton(static_cast<int>(tool));
}

void CMyPaintDlg::UpdateStatus()
{
    const auto show = [this](Pane pane, const CString& text)
    {
        if (m_statusBar.GetText(pane) != text)
        {
            m_statusBar.SetText(text, pane, 0);
        }
    };

    show(kHintPane, kToolHints[static_cast<int>(m_tool)]);
    show(kPointerPane, m_pointerText);

    CString text;
    if (m_document.HasSelection())
    {
        const CRect selection = m_document.Selection();
        text.Format(L"선택: %d × %d", selection.Width(), selection.Height());
    }
    show(kSelectionPane, text);
    text.Format(L"그림: %d × %d", m_document.Size().cx, m_document.Size().cy);
    show(kSizePane, text);
    text.Format(L"%g%%", m_canvas.Zoom() * 100);
    show(kZoomPane, text);
}

void CMyPaintDlg::OnCanvasPointerMoved(const CPoint* imagePoint)
{
    m_pointerText.Empty();
    if (imagePoint != nullptr)
    {
        m_pointerText.Format(L"%d, %d px", imagePoint->x, imagePoint->y);
    }
    UpdateStatus();
}

void CMyPaintDlg::OnCanvasViewChanged()
{
    UpdateStatus();
}

void CMyPaintDlg::OnCanvasChanged()
{
    UpdateTitle();
    UpdateCommands();
    UpdateStatus();
    if (m_inspecting)
    {
        UpdateInspection();
    }
}

void CMyPaintDlg::OnColorPicked(COLORREF color, bool asColor2)
{
    SetColor(asColor2, color);
    // 지금은 스포이트 도구가 실행 중이므로, 이 처리가 끝난 뒤에 원래 도구로 돌아간다.
    PostMessage(WM_COMMAND, ID_TOOL_SELECT + static_cast<UINT>(m_previousTool));
}

// ---------------------------------------------------------------- 키보드와 창 메시지

bool CMyPaintDlg::IsKeyForTextInput(const MSG& message) const
{
    wchar_t className[16]{};
    const CWnd* focus = GetFocus();
    if (focus == nullptr || ::GetClassName(focus->GetSafeHwnd(), className, 16) == 0 || _wcsicmp(className, L"Edit") != 0)
    {
        return false;
    }
    if (::GetKeyState(VK_CONTROL) < 0)
    {
        return message.wParam != 0 && wcschr(L"ACVXYZ", static_cast<wchar_t>(message.wParam)) != nullptr;
    }
    return message.wParam == VK_DELETE;
}

BOOL CMyPaintDlg::PreTranslateMessage(MSG* message)
{
    // 크기 조정 창처럼 다른 대화 상자가 받은 키는 건드리지 않는다.
    const bool isMine = message->hwnd == m_hWnd || ::IsChild(m_hWnd, message->hwnd);
    if (isMine && (message->message == WM_KEYDOWN || message->message == WM_SYSKEYDOWN))
    {
        if (message->wParam == VK_ESCAPE)
        {
            m_canvas.CancelTool();
            return TRUE;
        }
        // 글을 입력하는 중에는 Ctrl+C나 Delete 같은 키를 입력 칸에 넘긴다.
        if (IsKeyForTextInput(*message))
        {
            if (message->wParam == L'A')
            {
                GetFocus()->SendMessage(EM_SETSEL, 0, -1); // 여러 줄 입력 칸은 Ctrl+A를 지원하지 않는다.
                return TRUE;
            }
        }
        else if (!m_canvas.IsDragging() && ::TranslateAccelerator(m_hWnd, m_accelerators, message))
        {
            return TRUE;
        }
    }
    return CDialog::PreTranslateMessage(message);
}

void CMyPaintDlg::OnClose()
{
    if (ConfirmDiscard())
    {
        EndDialog(IDOK);
    }
}

BOOL CMyPaintDlg::OnQueryEndSession()
{
    return CDialog::OnQueryEndSession() && ConfirmDiscard();
}

void CMyPaintDlg::OnHScroll(UINT code, UINT position, CScrollBar* bar)
{
    if (bar != nullptr && bar->GetSafeHwnd() == m_widthSlider.GetSafeHwnd())
    {
        SetWidth(m_widthSlider.GetPos());
        if (code == TB_THUMBPOSITION) // 마우스로 끌어 놓았을 때만 온다. 방향키로 조절할 때는 포커스를 두어야 한다.
        {
            m_canvas.SetFocus(); // 굵기를 고른 뒤 방향키로 선택 영역을 바로 옮길 수 있게 한다.
        }
    }
    CDialog::OnHScroll(code, position, bar);
}

void CMyPaintDlg::OnDropFiles(HDROP drop)
{
    CString path;
    const UINT length = ::DragQueryFile(drop, 0, nullptr, 0);
    ::DragQueryFile(drop, 0, path.GetBuffer(static_cast<int>(length) + 1), length + 1);
    path.ReleaseBuffer();
    ::DragFinish(drop);
    if (!path.IsEmpty() && ConfirmDiscard())
    {
        OpenFile(path);
    }
}
