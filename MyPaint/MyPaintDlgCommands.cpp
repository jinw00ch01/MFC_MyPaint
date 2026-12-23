// 메뉴, 도구 모음, 단축키로 실행하는 명령.
// 명령은 대부분 '하던 입력을 확정하고(FinishTool) -> 문서를 바꾸고 -> 화면에 알린다(NotifyChanged)' 순서다.

#include "pch.h"
#include "MyPaintDlg.h"

#include "ImageClipboard.h"
#include "ImageFile.h"
#include "ResizeDlg.h"

#ifdef _DEBUG
#define new DEBUG_NEW
#endif

// ---------------------------------------------------------------- 파일

CString CMyPaintDlg::DisplayName() const
{
    return m_document.Path().IsEmpty() ? CString(L"제목 없음") : CString(::PathFindFileName(m_document.Path()));
}

bool CMyPaintDlg::ConfirmDiscard()
{
    m_canvas.FinishTool();
    if (!m_document.IsModified())
    {
        return true;
    }
    CString question;
    question.Format(L"'%s'의 변경 내용을 저장할까요?", DisplayName().GetString());
    switch (MessageBox(question, L"MyPaint", MB_YESNOCANCEL | MB_ICONQUESTION))
    {
    case IDYES:
        return SaveFile(false);
    case IDNO:
        return true;
    default:
        return false;
    }
}

bool CMyPaintDlg::OpenFile(const CString& path)
{
    CWaitCursor wait;
    DibImage image;
    CString error;
    if (!ImageFile::Load(path, image, error))
    {
        MessageBox(path + L"\n\n" + error, L"열기", MB_ICONWARNING);
        return false;
    }
    m_document.Reset(std::move(image), path);
    m_canvas.SetZoom(1.0, CPoint(0, 0));
    m_canvas.NotifyChanged();
    return true;
}

bool CMyPaintDlg::AskSavePath(CString& path)
{
    CString name = DisplayName();
    ::PathRemoveExtension(name.GetBuffer());
    name.ReleaseBuffer();

    CFileDialog dialog(FALSE, L"png", name, OFN_OVERWRITEPROMPT | OFN_HIDEREADONLY | OFN_PATHMUSTEXIST,
        ImageFile::kSaveFilter, this);
    while (dialog.DoModal() == IDOK)
    {
        path = dialog.GetPathName();
        if (ImageFile::CanSaveAs(path))
        {
            return true;
        }
        MessageBox(L"파일 이름의 확장자를 png, jpg, bmp 중 하나로 정해 주세요.", L"저장", MB_ICONWARNING);
    }
    return false;
}

bool CMyPaintDlg::SaveFile(bool askPath)
{
    m_canvas.FinishTool();
    if (m_document.IsFloating())
    {
        m_document.Deselect(); // 떠 있는 부분도 그림에 합쳐야 보이는 그대로 저장된다.
    }

    CString path = m_document.Path();
    if (askPath || path.IsEmpty() || !ImageFile::CanSaveAs(path))
    {
        if (!AskSavePath(path))
        {
            m_canvas.NotifyChanged();
            return false;
        }
    }

    CWaitCursor wait;
    CString error;
    const bool saved = ImageFile::Save(path, m_document.Image(), error);
    if (saved)
    {
        m_document.MarkSaved(path);
    }
    else
    {
        MessageBox(path + L"\n\n" + error, L"저장", MB_ICONWARNING);
    }
    m_canvas.NotifyChanged();
    return saved;
}

void CMyPaintDlg::OnFileNew()
{
    if (ConfirmDiscard())
    {
        const CSize size = m_document.Size();
        m_document.Reset(DibImage(size.cx, size.cy, RGB(255, 255, 255)), CString());
        m_canvas.NotifyChanged();
    }
}

void CMyPaintDlg::OnFileOpen()
{
    if (!ConfirmDiscard())
    {
        return;
    }
    CFileDialog dialog(TRUE, nullptr, nullptr, OFN_FILEMUSTEXIST | OFN_HIDEREADONLY, ImageFile::kOpenFilter, this);
    if (dialog.DoModal() == IDOK)
    {
        OpenFile(dialog.GetPathName());
    }
}

void CMyPaintDlg::OnFileSave()
{
    SaveFile(false);
}

void CMyPaintDlg::OnFileSaveAs()
{
    SaveFile(true);
}

void CMyPaintDlg::OnAppExit()
{
    OnClose();
}

// ---------------------------------------------------------------- 편집

void CMyPaintDlg::OnEditUndo()
{
    m_canvas.FinishTool();
    m_document.Undo();
    m_canvas.NotifyChanged();
}

void CMyPaintDlg::OnEditRedo()
{
    m_canvas.FinishTool();
    m_document.Redo();
    m_canvas.NotifyChanged();
}

void CMyPaintDlg::OnEditCopy()
{
    if (m_document.HasSelection() && !ImageClipboard::Copy(m_hWnd, m_document.CopySelection()))
    {
        MessageBox(L"다른 프로그램이 클립보드를 쓰고 있어 복사하지 못했습니다. 잠시 뒤 다시 시도해 주세요.", L"복사",
            MB_ICONWARNING);
    }
}

void CMyPaintDlg::OnEditCut()
{
    // 복사에 실패했는데 지우면 그림을 잃으므로, 성공했을 때만 지운다.
    if (m_document.HasSelection() && ImageClipboard::Copy(m_hWnd, m_document.CopySelection()))
    {
        OnEditClear();
    }
}

void CMyPaintDlg::OnEditPaste()
{
    DibImage image;
    if (!ImageClipboard::HasImage() || !ImageClipboard::Paste(m_hWnd, image))
    {
        MessageBox(L"클립보드에 붙여넣을 수 있는 그림이 없습니다.", L"붙여넣기", MB_ICONINFORMATION);
        return;
    }
    SetTool(ToolType::Select);
    m_document.PasteImage(std::move(image), m_canvas.VisibleTopLeft(), m_settings.color2);
    m_canvas.NotifyChanged();
}

void CMyPaintDlg::OnEditClear()
{
    m_document.DeleteSelection(m_settings.color2);
    m_canvas.NotifyChanged();
}

void CMyPaintDlg::OnEditSelectAll()
{
    SetTool(ToolType::Select);
    m_document.Select(m_document.Image().Bounds());
    m_canvas.NotifyChanged();
}

void CMyPaintDlg::OnEditDeselect()
{
    m_document.Deselect();
    m_canvas.NotifyChanged();
}

// ---------------------------------------------------------------- 보기

void CMyPaintDlg::OnViewZoomIn()
{
    m_canvas.ZoomStep(1);
}

void CMyPaintDlg::OnViewZoomOut()
{
    m_canvas.ZoomStep(-1);
}

void CMyPaintDlg::OnViewZoom100()
{
    m_canvas.SetZoom(1.0, CPoint(0, 0));
}

void CMyPaintDlg::OnViewZoomFit()
{
    m_canvas.ZoomToFit();
}

void CMyPaintDlg::OnViewGrid()
{
    m_canvas.ShowGrid(!m_canvas.IsGridVisible());
    UpdateCommands();
}

// ---------------------------------------------------------------- 이미지

void CMyPaintDlg::OnImageCrop()
{
    m_document.CropToSelection();
    m_canvas.NotifyChanged();
}

void CMyPaintDlg::ShowResizeDialog(bool scaleImage)
{
    m_canvas.FinishTool();
    CResizeDlg dialog(m_document.Size(), scaleImage ? CResizeDlg::Mode::ScaleImage : CResizeDlg::Mode::ResizeCanvas, this);
    if (dialog.DoModal() != IDOK || dialog.NewSize() == m_document.Size())
    {
        return;
    }
    CWaitCursor wait;
    if (dialog.SelectedMode() == CResizeDlg::Mode::ScaleImage)
    {
        m_document.ScaleImage(dialog.NewSize());
    }
    else
    {
        m_document.ResizeCanvas(dialog.NewSize(), m_settings.color2);
    }
    m_canvas.NotifyChanged();
}

void CMyPaintDlg::OnImageScale()
{
    ShowResizeDialog(true);
}

void CMyPaintDlg::OnImageCanvasSize()
{
    ShowResizeDialog(false);
}

void CMyPaintDlg::OnImageTransform(UINT id)
{
    core::Transform transform = core::Transform::RotateRight;
    switch (id)
    {
    case ID_IMAGE_ROTATE_RIGHT:
        transform = core::Transform::RotateRight;
        break;
    case ID_IMAGE_ROTATE_LEFT:
        transform = core::Transform::RotateLeft;
        break;
    case ID_IMAGE_ROTATE_180:
        transform = core::Transform::Rotate180;
        break;
    case ID_IMAGE_FLIP_HORIZONTAL:
        transform = core::Transform::FlipHorizontal;
        break;
    case ID_IMAGE_FLIP_VERTICAL:
        transform = core::Transform::FlipVertical;
        break;
    default:
        return;
    }
    m_canvas.FinishTool();
    m_document.Transform(transform, m_settings.color2);
    m_canvas.NotifyChanged();
}

void CMyPaintDlg::OnImageClear()
{
    m_canvas.FinishTool();
    m_document.ClearImage(m_settings.color2);
    m_canvas.NotifyChanged();
}

// ---------------------------------------------------------------- 도구와 그리기 설정

void CMyPaintDlg::SetTool(ToolType type)
{
    if (type != ToolType::Picker && type != ToolType::Zoom)
    {
        m_previousTool = type;
    }
    m_tool = type;
    m_canvas.SetTool(type);
    GetDlgItem(IDC_FONT)->EnableWindow(type == ToolType::Text);
    UpdateCommands();
    UpdateStatus();
}

void CMyPaintDlg::OnSelectTool(UINT id)
{
    SetTool(static_cast<ToolType>(id - ID_TOOL_SELECT));
    GotoDlgCtrl(&m_canvas);
}

void CMyPaintDlg::SetColor(bool isColor2, COLORREF color)
{
    (isColor2 ? m_settings.color2 : m_settings.color1) = color;
    m_colorPanel.SetColors(m_settings.color1, m_settings.color2);
    m_canvas.SettingsChanged();
}

void CMyPaintDlg::SetWidth(int width)
{
    m_settings.width = std::clamp(width, m_widthSlider.GetRangeMin(), m_widthSlider.GetRangeMax());
    m_widthSlider.SetPos(m_settings.width);
    CString text;
    text.Format(L"%dpx", m_settings.width);
    SetDlgItemText(IDC_WIDTH_VALUE, text);
    m_canvas.SettingsChanged();
}

void CMyPaintDlg::OnWidthIncrease()
{
    SetWidth(m_settings.width + 1);
}

void CMyPaintDlg::OnWidthDecrease()
{
    SetWidth(m_settings.width - 1);
}

void CMyPaintDlg::OnShapeStyleClicked(UINT id)
{
    m_settings.outline = IsDlgButtonChecked(IDC_OUTLINE) != 0;
    m_settings.fill = IsDlgButtonChecked(IDC_FILL) != 0;
    if (!m_settings.outline && !m_settings.fill)
    {
        // 둘 다 끄면 아무것도 그려지지 않으므로 다른 하나를 켠다.
        const bool turnOnFill = id == IDC_OUTLINE;
        m_settings.outline = !turnOnFill;
        m_settings.fill = turnOnFill;
        CheckDlgButton(turnOnFill ? IDC_FILL : IDC_OUTLINE, BST_CHECKED);
    }
    m_canvas.SetFocus();
}

void CMyPaintDlg::OnFontClicked()
{
    // 글꼴 대화 상자는 시스템 DPI 기준 높이를 쓰므로 그림 기준(96 DPI) 높이와 서로 바꿔 준다.
    LOGFONT font = m_settings.font;
    font.lfHeight = ::MulDiv(font.lfHeight, static_cast<int>(::GetDpiForSystem()), 96);

    CFontDialog dialog(&font, CF_EFFECTS | CF_SCREENFONTS | CF_NOVERTFONTS, nullptr, this);
    dialog.m_cf.rgbColors = m_settings.color1;
    if (dialog.DoModal() != IDOK)
    {
        return;
    }
    dialog.GetCurrentFont(&font);
    font.lfHeight = -::MulDiv(dialog.GetSize(), 96, 720); // GetSize는 1/10 포인트 단위다.
    m_settings.font = font;
    if (dialog.GetColor() != m_settings.color1)
    {
        SetColor(false, dialog.GetColor());
    }
    m_canvas.SettingsChanged();
}

void CMyPaintDlg::OnEditColorClicked()
{
    const bool isColor2 = m_colorPanel.IsColor2Active();
    CColorDialog dialog(isColor2 ? m_settings.color2 : m_settings.color1, CC_FULLOPEN | CC_RGBINIT, this);
    if (dialog.DoModal() == IDOK)
    {
        SetColor(isColor2, dialog.GetColor());
    }
}

// ---------------------------------------------------------------- 비전 검사

void CMyPaintDlg::OnInspectMode()
{
    m_inspecting = !m_inspecting;
    if (!m_inspecting && ::IsChild(m_inspectionPanel, ::GetFocus()))
    {
        // 포커스가 숨은 패널에 남으면 방향키가 캔버스로 가지 않는다. SetFocus로 옮기면 CSV 단추에 기본 단추
        // 스타일이 남아, 나중에 Tab으로 돌아왔을 때 Enter가 듣지 않는다. GotoDlgCtrl은 이 스타일도 정리한다.
        GotoDlgCtrl(&m_canvas);
    }
    m_inspectionPanel.ShowWindow(m_inspecting ? SW_SHOW : SW_HIDE);
    Layout();
    UpdateInspection();
    UpdateCommands();
}

void CMyPaintDlg::UpdateInspection()
{
    if (!m_inspecting)
    {
        m_canvas.SetInspection(nullptr, false);
        return;
    }

    // 선택 영역이 있으면 그 안만 검사한다. 떠 있는 이미지가 있으면 보이는 그대로 합쳐서 검사한다.
    const CRect area = m_document.HasSelection() ? m_document.Selection() : m_document.Image().Bounds();
    const core::Rect roi{ area.left, area.top, area.Width(), area.Height() };
    const core::InspectionParams params = m_inspectionPanel.Params();
    if (m_document.IsFloating())
    {
        const DibImage visible = m_document.Flattened();
        m_inspection = core::Inspect(visible.View(), roi, params);
    }
    else
    {
        const DibImage& image = m_document.Image();
        m_inspection = core::Inspect(image.View(), roi, params);
    }
    m_inspectionPanel.ShowResult(m_inspection);
    m_canvas.SetInspection(&m_inspection, m_inspectionPanel.IsBinaryShown());
}

void CMyPaintDlg::OnInspectBinary()
{
    if (m_inspecting)
    {
        m_inspectionPanel.ToggleBinary();
    }
}

void CMyPaintDlg::OnInspectExport()
{
    if (!m_inspecting)
    {
        return;
    }
    CString name = DisplayName();
    ::PathRemoveExtension(name.GetBuffer());
    name.ReleaseBuffer();
    CFileDialog dialog(FALSE, L"csv", name + L"_검사결과", OFN_OVERWRITEPROMPT | OFN_HIDEREADONLY | OFN_PATHMUSTEXIST,
        L"CSV 파일 (*.csv)|*.csv||", this);
    if (dialog.DoModal() != IDOK)
    {
        return;
    }

    const std::string csv = core::ToCsv(m_inspectionPanel.Params(), m_inspection);
    try
    {
        CFile file(dialog.GetPathName(), CFile::modeCreate | CFile::modeWrite | CFile::shareDenyWrite);
        const BYTE utf8Mark[]{ 0xEF, 0xBB, 0xBF }; // Excel이 한글을 올바르게 읽도록 붙인다.
        file.Write(utf8Mark, sizeof(utf8Mark));
        file.Write(csv.data(), static_cast<UINT>(csv.size()));
        file.Close();
    }
    catch (CFileException* e)
    {
        e->Delete();
        MessageBox(L"파일을 쓸 수 없습니다. 다른 프로그램에서 열려 있는지 확인해 주세요.", L"CSV 저장", MB_ICONWARNING);
    }
}

// ---------------------------------------------------------------- 도움말

void CMyPaintDlg::OnHelpUsage()
{
    MessageBox(
        L"[그리기]\n"
        L"왼쪽 단추는 색 1, 오른쪽 단추는 색 2로 그립니다.\n"
        L"도형을 그릴 때 Shift를 누르면 비율이 고정됩니다.\n"
        L"그리는 중에 Esc나 다른 마우스 단추를 누르면 취소됩니다.\n"
        L"\n"
        L"[선택]\n"
        L"안쪽을 끌면 이동하고, Ctrl을 누르고 끌면 복사합니다.\n"
        L"방향키로 1픽셀씩 옮길 수 있습니다.\n"
        L"\n"
        L"[보기]\n"
        L"Ctrl+마우스 휠로 확대하고 축소합니다.\n"
        L"\n"
        L"[비전 검사]\n"
        L"F5로 켜고 끕니다. 현재 그림에서 결함을 찾아 번호를 붙입니다.\n"
        L"선택 영역이 있으면 그 안만 검사합니다.\n"
        L"F6을 누르면 이진화 영상을 볼 수 있습니다(흰색이 결함 후보).",
        L"MyPaint 사용법", MB_ICONINFORMATION);
}
