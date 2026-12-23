#include "pch.h"
#include "TextTool.h"

#include "CanvasView.h"

#include <imm.h>
#pragma comment(lib, "imm32.lib")

#ifdef _DEBUG
#define new DEBUG_NEW
#endif

namespace
{

constexpr UINT kTextBoxId = 1;
constexpr int kDefaultTextWidth = 240;
constexpr int kMinTextWidth = 16;

} // namespace

// ---------------------------------------------------------------- 글 입력 상자

BEGIN_MESSAGE_MAP(CTextBox, CEdit)
    ON_WM_CTLCOLOR_REFLECT()
    ON_CONTROL_REFLECT(EN_CHANGE, &CTextBox::OnTextChanged)
END_MESSAGE_MAP()

void CTextBox::SetTextColor(COLORREF color)
{
    // 흰 글씨를 쓸 때 흰 상자에 묻히지 않도록 글자색이 밝으면 어두운 바탕을 쓴다.
    const int brightness = (GetRValue(color) * 299 + GetGValue(color) * 587 + GetBValue(color) * 114) / 1000;
    m_textColor = color;
    m_backColor = brightness > 160 ? RGB(64, 64, 64) : RGB(255, 255, 255);
    m_backBrush.DeleteObject();
    m_backBrush.CreateSolidBrush(m_backColor);
    Invalidate();
}

void CTextBox::CompleteComposition()
{
    const HIMC context = ::ImmGetContext(m_hWnd);
    if (context == nullptr)
    {
        return;
    }
    ::ImmNotifyIME(context, NI_COMPOSITIONSTR, CPS_COMPLETE, 0);
    ::ImmReleaseContext(m_hWnd, context);

    // 확정된 글자는 바로 들어오지 않고 WM_CHAR로 큐에 쌓이므로, 글을 읽기 전에 처리해 둔다.
    MSG message{};
    while (::PeekMessage(&message, m_hWnd, WM_CHAR, WM_CHAR, PM_REMOVE))
    {
        ::DispatchMessage(&message);
    }
}

HBRUSH CTextBox::CtlColor(CDC* dc, UINT /*type*/)
{
    dc->SetTextColor(m_textColor);
    dc->SetBkColor(m_backColor);
    return m_backBrush;
}

void CTextBox::OnTextChanged()
{
    if (onTextChanged)
    {
        onTextChanged();
    }
}

// ---------------------------------------------------------------- 텍스트 도구

TextTool::TextTool(CCanvasView& canvas) : Tool(canvas)
{
    m_textBox.onTextChanged = [this] { GrowToFitText(); };
}

TextTool::~TextTool()
{
    CloseTextBox();
}

void TextTool::OnPress(const PointerEvent& e)
{
    if (IsEditing())
    {
        Finish(); // 상자 밖을 눌렀으므로 쓰던 글을 확정한다. 새 상자는 다음 끌기부터 만든다.
        return;
    }
    m_dragging = true;
    m_start = e.point;
    m_frame = CRect(e.point, CSize(0, 0));
}

void TextTool::OnDrag(const PointerEvent& e)
{
    if (m_dragging)
    {
        m_frame = CRect(m_start, e.point);
        m_frame.NormalizeRect();
        m_canvas.Invalidate(FALSE);
    }
}

void TextTool::OnRelease(const PointerEvent& e)
{
    if (m_dragging)
    {
        OnDrag(e);
        m_dragging = false;
        OpenTextBox();
    }
}

void TextTool::Cancel()
{
    m_dragging = false;
    CloseTextBox();
}

void TextTool::Finish()
{
    m_dragging = false;
    if (!IsEditing())
    {
        return;
    }
    m_textBox.CompleteComposition();
    if (m_textBox.GetWindowTextLength() > 0)
    {
        m_document.BeginEdit();
        DrawTo(m_document.EditImage());
        m_document.EndEdit();
    }
    CloseTextBox();
    m_canvas.NotifyChanged();
}

void TextTool::OnViewChanged()
{
    if (IsEditing())
    {
        UpdateTextBox();
    }
}

void TextTool::OnSettingsChanged()
{
    if (IsEditing())
    {
        UpdateTextBox();
        GrowToFitText();
        m_canvas.Invalidate(FALSE);
    }
}

void TextTool::DrawOverlay(CDC& dc) const
{
    if (m_dragging || IsEditing())
    {
        CRect frame = m_canvas.ImageToClient(m_frame);
        frame.InflateRect(3, 3);
        m_canvas.DrawDashedFrame(dc, frame);
    }
}

HCURSOR TextTool::Cursor(CPoint /*imagePoint*/) const
{
    return ::LoadCursor(nullptr, IDC_IBEAM);
}

void TextTool::OpenTextBox()
{
    // 끌지 않고 누르기만 했으면 한 줄짜리 기본 상자를 만든다.
    if (m_frame.Width() < kMinTextWidth)
    {
        m_frame.right = m_frame.left + kDefaultTextWidth;
    }
    m_frame.bottom = std::max(m_frame.bottom, static_cast<LONG>(m_frame.top + LineHeight()));

    const DWORD style = WS_CHILD | WS_VISIBLE | ES_MULTILINE | ES_AUTOVSCROLL | ES_WANTRETURN;
    if (m_textBox.Create(style, CRect(0, 0, 10, 10), &m_canvas, kTextBoxId))
    {
        UpdateTextBox();
        m_textBox.SetFocus();
        m_canvas.Invalidate(FALSE);
    }
}

void TextTool::CloseTextBox()
{
    if (IsEditing())
    {
        m_textBox.DestroyWindow();
        m_canvas.SetFocus();
    }
    m_frame.SetRectEmpty();
}

void TextTool::UpdateTextBox()
{
    const LOGFONT font = FontAt(m_canvas.Zoom());
    CFont newFont;
    newFont.CreateFontIndirect(&font);
    m_textBox.SetFont(&newFont);
    m_textBoxFont.DeleteObject();
    m_textBoxFont.Attach(newFont.Detach());

    m_textBox.SetTextColor(m_settings.color1);
    m_textBox.MoveWindow(m_canvas.ImageToClient(m_frame));
    m_textBox.SetMargins(0, 0);
}

void TextTool::GrowToFitText()
{
    const int needed = m_textBox.GetLineCount() * LineHeight();
    if (needed > m_frame.Height())
    {
        m_frame.bottom = m_frame.top + needed;
        m_textBox.MoveWindow(m_canvas.ImageToClient(m_frame));
        m_textBox.LineScroll(-m_textBox.GetFirstVisibleLine()); // 넓어졌으므로 첫 줄부터 보이게 한다.
        m_canvas.Invalidate(FALSE);
    }
}

void TextTool::DrawTo(DibImage& image) const
{
    CString text;
    m_textBox.GetWindowText(text);

    DibDC dc(image);
    LOGFONT description = FontAt(1.0);
    description.lfQuality = ANTIALIASED_QUALITY; // ClearType은 글자 둘레에 색 번짐을 남기므로 쓰지 않는다.
    CFont font;
    font.CreateFontIndirect(&description);
    CFont* oldFont = dc.SelectObject(&font);
    dc.SetTextColor(m_settings.color1);
    dc.SetBkMode(TRANSPARENT);

    // 화면에서 줄이 바뀐 자리를 그대로 따르도록 입력 상자의 줄 단위로 그린다.
    TEXTMETRIC metrics{};
    dc.GetTextMetrics(&metrics);
    for (int line = 0; line < m_textBox.GetLineCount(); ++line)
    {
        const int start = m_textBox.LineIndex(line);
        CString content = text.Mid(start, m_textBox.LineLength(start));
        dc.TabbedTextOut(m_frame.left, m_frame.top + line * metrics.tmHeight, content, 0, nullptr, m_frame.left);
    }
    dc.SelectObject(oldFont);
}

LOGFONT TextTool::FontAt(double zoom) const
{
    LOGFONT font = m_settings.font;
    font.lfHeight = std::min(-1L, std::lround(font.lfHeight * zoom));
    return font;
}

int TextTool::LineHeight() const
{
    CClientDC dc(&m_canvas);
    const LOGFONT description = FontAt(1.0);
    CFont font;
    font.CreateFontIndirect(&description);
    CFont* oldFont = dc.SelectObject(&font);
    TEXTMETRIC metrics{};
    dc.GetTextMetrics(&metrics);
    dc.SelectObject(oldFont);
    return metrics.tmHeight;
}
