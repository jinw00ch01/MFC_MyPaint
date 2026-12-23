#include "pch.h"
#include "CanvasView.h"

#ifdef _DEBUG
#define new DEBUG_NEW
#endif

namespace
{

constexpr double kZoomLevels[]{ 0.125, 0.25, 0.5, 1, 2, 3, 4, 5, 6, 7, 8, 12, 16 };
constexpr double kMinZoomForGrid = 4.0;

constexpr COLORREF kWorkspaceColor = RGB(203, 211, 223);
constexpr COLORREF kDefectColor = RGB(230, 0, 35);
constexpr COLORREF kHighlightColor = RGB(0, 102, 255);

constexpr int kMargin = 8; // 창 가장자리와 그림 사이의 간격(96 DPI 기준)
constexpr int kHandleSize = 7;

CRect ToCRect(const core::Rect& rc)
{
    return CRect(CPoint(rc.x, rc.y), CSize(rc.width, rc.height));
}

} // namespace

BEGIN_MESSAGE_MAP(CCanvasView, CWnd)
    ON_WM_PAINT()
    ON_WM_ERASEBKGND()
    ON_WM_SIZE()
    ON_WM_HSCROLL()
    ON_WM_VSCROLL()
    ON_WM_MOUSEWHEEL()
    ON_WM_MOUSEHWHEEL()
    ON_WM_LBUTTONDOWN()
    ON_WM_LBUTTONUP()
    ON_WM_RBUTTONDOWN()
    ON_WM_RBUTTONUP()
    ON_WM_MOUSEMOVE()
    ON_WM_MOUSELEAVE()
    ON_WM_CAPTURECHANGED()
    ON_WM_SETCURSOR()
    ON_WM_KEYDOWN()
    ON_WM_GETDLGCODE()
    ON_WM_CLOSE()
END_MESSAGE_MAP()

CCanvasView::CCanvasView(PaintDocument& document, const DrawSettings& settings, CanvasListener& listener)
    : m_document(document), m_settings(settings), m_listener(listener)
{
}

BOOL CCanvasView::Create(CWnd* parent, UINT id)
{
    const CString className = AfxRegisterWndClass(0, nullptr, nullptr, nullptr);
    const DWORD style = WS_CHILD | WS_VISIBLE | WS_CLIPCHILDREN | WS_TABSTOP | WS_HSCROLL | WS_VSCROLL;
    m_tool = CreateTool(ToolType::Pencil, *this);
    return CWnd::CreateEx(0, className, L"캔버스", style, CRect(0, 0, 0, 0), parent, id);
}

int CCanvasView::Scale(int value) const
{
    return ::MulDiv(value, static_cast<int>(::GetDpiForWindow(GetSafeHwnd())), 96);
}

// ---------------------------------------------------------------- 도구

void CCanvasView::SetTool(ToolType type)
{
    if (IsDragging())
    {
        CancelTool();
    }
    FinishTool();
    if (type != ToolType::Select && m_document.HasSelection())
    {
        m_document.Deselect(); // 그림판처럼 다른 도구를 고르면 선택을 푼다.
        NotifyChanged();
    }
    m_tool = CreateTool(type, *this);
}

void CCanvasView::FinishTool()
{
    m_tool->Finish();
}

void CCanvasView::CancelTool()
{
    const bool wasDragging = IsDragging();
    m_drag = Drag::None; // ReleaseCapture가 부르는 OnCaptureChanged에서 두 번 취소하지 않게 먼저 바꾼다.
    if (wasDragging)
    {
        ReleaseCapture();
    }
    m_tool->Cancel();
    NotifyChanged();
}

void CCanvasView::SettingsChanged()
{
    m_tool->OnSettingsChanged();
}

PointerEvent CCanvasView::MakeEvent(UINT flags, CPoint point) const
{
    PointerEvent e;
    e.point = ClientToImage(point);
    e.rightButton = m_rightButton;
    e.shift = (flags & MK_SHIFT) != 0;
    e.ctrl = (flags & MK_CONTROL) != 0;
    return e;
}

void CCanvasView::BeginDrag(UINT flags, CPoint point, bool rightButton)
{
    if (IsDragging())
    {
        CancelTool(); // 끄는 중에 다른 단추를 누르면 그림판처럼 그리던 것을 취소한다.
        return;
    }

    SetFocus();
    SetCapture();
    m_rightButton = rightButton;
    m_handle = rightButton ? Handle::None : HandleAt(point);
    if (m_handle != Handle::None)
    {
        FinishTool();
        m_drag = Drag::Resize;
        m_newSize = m_document.Size();
        return;
    }
    m_drag = Drag::Tool;
    m_tool->OnPress(MakeEvent(flags, point));
}

void CCanvasView::EndDrag(UINT flags, CPoint point, bool rightButton)
{
    if (!IsDragging() || rightButton != m_rightButton)
    {
        return;
    }
    const Drag finished = m_drag;
    m_drag = Drag::None; // ReleaseCapture가 부르는 OnCaptureChanged를 취소로 오해하지 않게 먼저 바꾼다.
    ReleaseCapture();

    if (finished == Drag::Tool)
    {
        m_tool->OnRelease(MakeEvent(flags, point));
    }
    else if (m_newSize != m_document.Size())
    {
        m_document.ResizeCanvas(m_newSize, m_settings.color2);
    }
    NotifyChanged();
}

void CCanvasView::OnLButtonDown(UINT flags, CPoint point)
{
    BeginDrag(flags, point, false);
}

void CCanvasView::OnRButtonDown(UINT flags, CPoint point)
{
    BeginDrag(flags, point, true);
}

void CCanvasView::OnLButtonUp(UINT flags, CPoint point)
{
    EndDrag(flags, point, false);
}

void CCanvasView::OnRButtonUp(UINT flags, CPoint point)
{
    EndDrag(flags, point, true);
}

void CCanvasView::OnMouseMove(UINT flags, CPoint point)
{
    const CPoint imagePoint = ClientToImage(point);
    if (m_drag == Drag::Tool)
    {
        m_tool->OnDrag(MakeEvent(flags, point));
    }
    else if (m_drag == Drag::Resize)
    {
        CSize size = m_document.Size();
        if (m_handle != Handle::Bottom)
        {
            size.cx = std::max(1L, imagePoint.x);
        }
        if (m_handle != Handle::Right)
        {
            size.cy = std::max(1L, imagePoint.y);
        }
        if (DibImage::IsValidSize(size.cx, size.cy))
        {
            m_newSize = size;
            Invalidate(FALSE);
        }
    }

    const bool inside = IsDragging() || m_document.Image().Bounds().PtInRect(imagePoint);
    m_listener.OnCanvasPointerMoved(inside ? &imagePoint : nullptr);

    if (!m_trackingLeave)
    {
        TRACKMOUSEEVENT track{ sizeof(track), TME_LEAVE, m_hWnd, 0 };
        m_trackingLeave = ::TrackMouseEvent(&track) != FALSE;
    }
}

void CCanvasView::OnMouseLeave()
{
    m_trackingLeave = false;
    m_listener.OnCanvasPointerMoved(nullptr);
}

void CCanvasView::OnCaptureChanged(CWnd* newOwner)
{
    if (IsDragging())
    {
        m_drag = Drag::None;
        m_tool->Cancel();
        NotifyChanged();
    }
    CWnd::OnCaptureChanged(newOwner);
}

BOOL CCanvasView::OnSetCursor(CWnd* window, UINT hitTest, UINT message)
{
    if (hitTest != HTCLIENT || window != this)
    {
        return CWnd::OnSetCursor(window, hitTest, message);
    }

    CPoint point;
    ::GetCursorPos(&point);
    ScreenToClient(&point);
    switch (m_drag == Drag::Resize ? m_handle : HandleAt(point))
    {
    case Handle::Right:
        ::SetCursor(::LoadCursor(nullptr, IDC_SIZEWE));
        break;
    case Handle::Bottom:
        ::SetCursor(::LoadCursor(nullptr, IDC_SIZENS));
        break;
    case Handle::Corner:
        ::SetCursor(::LoadCursor(nullptr, IDC_SIZENWSE));
        break;
    case Handle::None:
        ::SetCursor(m_tool->Cursor(ClientToImage(point)));
        break;
    }
    return TRUE;
}

UINT CCanvasView::OnGetDlgCode()
{
    return DLGC_WANTARROWS | DLGC_WANTCHARS; // 방향키를 대화 상자의 포커스 이동에 뺏기지 않는다.
}

void CCanvasView::OnKeyDown(UINT key, UINT repeatCount, UINT flags)
{
    CPoint step(0, 0);
    switch (key)
    {
    case VK_LEFT:
        step.x = -1;
        break;
    case VK_RIGHT:
        step.x = 1;
        break;
    case VK_UP:
        step.y = -1;
        break;
    case VK_DOWN:
        step.y = 1;
        break;
    default:
        CWnd::OnKeyDown(key, repeatCount, flags);
        return;
    }

    if (IsDragging())
    {
        return;
    }
    if (m_document.HasSelection())
    {
        m_document.LiftSelection(m_settings.color2);
        m_document.MoveSelectionTo(m_document.Selection().TopLeft() + step);
        NotifyChanged();
    }
    else
    {
        ScrollTo(m_scroll + CPoint(step.x * Scale(32), step.y * Scale(32)));
    }
}

void CCanvasView::OnClose()
{
    // 여러 줄 입력 상자는 Esc를 받으면 부모에게 WM_CLOSE를 보낸다. 캔버스가 없어지지 않게 막는다.
}

// ---------------------------------------------------------------- 좌표, 배율, 스크롤

CPoint CCanvasView::ClientToImage(CPoint point) const
{
    const int margin = Scale(kMargin);
    return CPoint(static_cast<int>(std::floor((point.x + m_scroll.x - margin) / m_zoom)),
        static_cast<int>(std::floor((point.y + m_scroll.y - margin) / m_zoom)));
}

CPoint CCanvasView::ImageToClient(CPoint point) const
{
    const int margin = Scale(kMargin);
    return CPoint(static_cast<int>(std::lround(point.x * m_zoom)) - m_scroll.x + margin,
        static_cast<int>(std::lround(point.y * m_zoom)) - m_scroll.y + margin);
}

CRect CCanvasView::ImageToClient(const CRect& rc) const
{
    return CRect(ImageToClient(rc.TopLeft()), ImageToClient(rc.BottomRight()));
}

CPoint CCanvasView::VisibleTopLeft() const
{
    const CPoint topLeft = ClientToImage(CPoint(0, 0));
    return CPoint(std::max(0L, topLeft.x), std::max(0L, topLeft.y));
}

CSize CCanvasView::ContentSize() const
{
    const int extra = 2 * Scale(kMargin) + Scale(kHandleSize);
    return CSize(static_cast<int>(std::ceil(m_document.Size().cx * m_zoom)) + extra,
        static_cast<int>(std::ceil(m_document.Size().cy * m_zoom)) + extra);
}

void CCanvasView::UpdateScrollBars()
{
    // 한쪽 스크롤 막대가 나타나거나 사라지면 다른 쪽 길이가 달라지므로 두 번 맞춘다.
    for (int pass = 0; pass < 2; ++pass)
    {
        const CSize content = ContentSize();
        CRect client;
        GetClientRect(&client);
        m_scroll.x = std::clamp(m_scroll.x, 0L, std::max(0L, content.cx - client.Width()));
        m_scroll.y = std::clamp(m_scroll.y, 0L, std::max(0L, content.cy - client.Height()));

        SCROLLINFO info{ sizeof(info), SIF_RANGE | SIF_PAGE | SIF_POS };
        info.nMax = content.cx - 1;
        info.nPage = client.Width();
        info.nPos = m_scroll.x;
        SetScrollInfo(SB_HORZ, &info);

        GetClientRect(&client);
        info.nMax = content.cy - 1;
        info.nPage = client.Height();
        info.nPos = m_scroll.y;
        SetScrollInfo(SB_VERT, &info);
    }
}

void CCanvasView::ScrollTo(CPoint position)
{
    const CPoint before = m_scroll;
    m_scroll = position;
    UpdateScrollBars();
    if (m_scroll != before)
    {
        Invalidate(FALSE);
        m_tool->OnViewChanged();
    }
}

void CCanvasView::HandleScroll(int bar, UINT code)
{
    SCROLLINFO info{ sizeof(info), SIF_ALL };
    GetScrollInfo(bar, &info, SIF_ALL);

    int position = info.nPos;
    const int page = static_cast<int>(info.nPage);
    switch (code)
    {
    case SB_LINELEFT: // SB_LINEUP과 값이 같다. 아래도 마찬가지다.
        position -= Scale(32);
        break;
    case SB_LINERIGHT:
        position += Scale(32);
        break;
    case SB_PAGELEFT:
        position -= page;
        break;
    case SB_PAGERIGHT:
        position += page;
        break;
    case SB_THUMBTRACK:
    case SB_THUMBPOSITION:
        position = info.nTrackPos; // 메시지에 실려 오는 위치는 16비트라서 큰 그림에서 잘린다.
        break;
    default:
        return;
    }
    ScrollTo(bar == SB_HORZ ? CPoint(position, m_scroll.y) : CPoint(m_scroll.x, position));
}

void CCanvasView::OnHScroll(UINT code, UINT /*position*/, CScrollBar* /*bar*/)
{
    HandleScroll(SB_HORZ, code);
}

void CCanvasView::OnVScroll(UINT code, UINT /*position*/, CScrollBar* /*bar*/)
{
    HandleScroll(SB_VERT, code);
}

BOOL CCanvasView::OnMouseWheel(UINT flags, short delta, CPoint screenPoint)
{
    if (IsDragging())
    {
        return TRUE;
    }
    if ((flags & MK_CONTROL) != 0)
    {
        // 터치패드는 한 칸(120)보다 작은 값을 여러 번 보내므로 모아서 한 단계씩 바꾼다.
        CPoint anchor = screenPoint;
        ScreenToClient(&anchor);
        m_wheelRemainder += delta;
        while (std::abs(m_wheelRemainder) >= WHEEL_DELTA)
        {
            const int direction = m_wheelRemainder > 0 ? 1 : -1;
            ZoomStep(direction, anchor);
            m_wheelRemainder -= direction * WHEEL_DELTA;
        }
        return TRUE;
    }

    const int distance = ::MulDiv(delta, Scale(96), WHEEL_DELTA);
    const bool horizontal = (flags & MK_SHIFT) != 0;
    ScrollTo(m_scroll - (horizontal ? CPoint(distance, 0) : CPoint(0, distance)));
    return TRUE;
}

void CCanvasView::OnMouseHWheel(UINT /*flags*/, short delta, CPoint /*screenPoint*/)
{
    if (!IsDragging())
    {
        ScrollTo(m_scroll + CPoint(::MulDiv(delta, Scale(96), WHEEL_DELTA), 0));
    }
}

void CCanvasView::SetZoom(double zoom, CPoint anchor)
{
    const int margin = Scale(kMargin);
    const double imageX = (anchor.x + m_scroll.x - margin) / m_zoom;
    const double imageY = (anchor.y + m_scroll.y - margin) / m_zoom;

    m_zoom = zoom;
    m_scroll.x = std::lround(imageX * zoom) + margin - anchor.x;
    m_scroll.y = std::lround(imageY * zoom) + margin - anchor.y;
    UpdateScrollBars();
    Invalidate(FALSE);
    m_tool->OnViewChanged();
    m_listener.OnCanvasViewChanged();
}

void CCanvasView::ZoomStep(int direction, CPoint anchor)
{
    if (direction > 0)
    {
        const auto next = std::upper_bound(std::begin(kZoomLevels), std::end(kZoomLevels), m_zoom);
        if (next != std::end(kZoomLevels))
        {
            SetZoom(*next, anchor);
        }
    }
    else
    {
        const auto current = std::lower_bound(std::begin(kZoomLevels), std::end(kZoomLevels), m_zoom);
        if (current != std::begin(kZoomLevels))
        {
            SetZoom(*std::prev(current), anchor);
        }
    }
}

void CCanvasView::ZoomStep(int direction)
{
    CRect client;
    GetClientRect(&client);
    ZoomStep(direction, client.CenterPoint());
}

void CCanvasView::ZoomToFit()
{
    CRect client;
    GetClientRect(&client);
    const int extra = 2 * Scale(kMargin) + Scale(kHandleSize);
    const double fit = std::min(static_cast<double>(client.Width() - extra) / m_document.Size().cx,
        static_cast<double>(client.Height() - extra) / m_document.Size().cy);

    // 픽셀이 고르게 보이도록 정해진 배율 가운데 창에 들어가는 가장 큰 것을 고른다.
    double zoom = kZoomLevels[0];
    for (const double level : kZoomLevels)
    {
        if (level <= fit)
        {
            zoom = level;
        }
    }
    m_scroll = CPoint(0, 0);
    SetZoom(zoom, CPoint(0, 0));
}

void CCanvasView::ShowGrid(bool show)
{
    m_showGrid = show;
    Invalidate(FALSE);
}

void CCanvasView::OnSize(UINT type, int width, int height)
{
    CWnd::OnSize(type, width, height);
    UpdateScrollBars();
    Invalidate(FALSE);
    m_tool->OnViewChanged();
}

// ---------------------------------------------------------------- 갱신

void CCanvasView::InvalidateImage(const CRect& imageRect)
{
    if (m_zoom < 1.0)
    {
        // 축소해서 볼 때는 여러 픽셀을 섞어 그리므로, 일부만 다시 그리면 경계가 어긋나 보인다.
        Invalidate(FALSE);
        return;
    }
    CRect changed = ImageToClient(imageRect);
    changed.InflateRect(1, 1);
    InvalidateRect(&changed, FALSE);
}

void CCanvasView::NotifyChanged()
{
    UpdateScrollBars();
    Invalidate(FALSE);
    m_listener.OnCanvasChanged();
}

void CCanvasView::SetInspection(const core::InspectionResult* result, bool showBinary)
{
    m_inspection = result;
    m_highlighted = -1; // 결과가 바뀌면 결함의 번호도 바뀐다.
    ShowBinary(showBinary);
}

void CCanvasView::ShowBinary(bool show)
{
    m_binaryImage = DibImage();
    if (show && m_inspection != nullptr && !m_inspection->roi.IsEmpty())
    {
        const auto& mask = m_inspection->mask;
        m_binaryImage = DibImage(mask.width, mask.height, RGB(0, 0, 0));
        core::Pixel* pixels = m_binaryImage.View().pixels;
        std::transform(mask.pixels.begin(), mask.pixels.end(), pixels,
            [](std::uint8_t value) { return value != 0 ? core::kRgbMask : core::Pixel{ 0 }; });
    }
    Invalidate(FALSE);
}

void CCanvasView::HighlightDefect(int index)
{
    m_highlighted = index;
    if (m_inspection != nullptr && index >= 0 && index < static_cast<int>(m_inspection->defects.size()))
    {
        // 화면 밖에 있는 결함이면 가운데로 오도록 스크롤한다.
        CRect client;
        GetClientRect(&client);
        const CRect box = ImageToClient(ToCRect(m_inspection->defects[index].box));
        CRect overlap;
        overlap.IntersectRect(box, client);
        if (overlap != box)
        {
            ScrollTo(m_scroll + (box.CenterPoint() - client.CenterPoint()));
        }
    }
    Invalidate(FALSE);
}

// ---------------------------------------------------------------- 캔버스 크기 조절점

CRect CCanvasView::HandleRect(Handle handle) const
{
    const CRect image = ImageToClient(m_document.Image().Bounds());
    const int size = Scale(kHandleSize);
    CPoint position = image.BottomRight();
    if (handle == Handle::Right)
    {
        position.y = image.CenterPoint().y - size / 2;
    }
    else if (handle == Handle::Bottom)
    {
        position.x = image.CenterPoint().x - size / 2;
    }
    return CRect(position, CSize(size, size));
}

CCanvasView::Handle CCanvasView::HandleAt(CPoint point) const
{
    for (const Handle handle : { Handle::Corner, Handle::Right, Handle::Bottom })
    {
        CRect area = HandleRect(handle);
        area.InflateRect(0, 0, Scale(3), Scale(3)); // 작은 점을 쉽게 잡도록 바깥쪽으로 조금 넓힌다.
        if (area.PtInRect(point))
        {
            return handle;
        }
    }
    return Handle::None;
}

// ---------------------------------------------------------------- 그리기

BOOL CCanvasView::OnEraseBkgnd(CDC* /*dc*/)
{
    return TRUE; // OnPaint가 빈틈없이 그리므로 배경을 따로 지우지 않는다.
}

void CCanvasView::OnPaint()
{
    CPaintDC screen(this);
    CRect client;
    GetClientRect(&client);
    CRect dirty;
    if (!dirty.IntersectRect(&screen.m_ps.rcPaint, &client))
    {
        return;
    }

    if (m_backBufferSize != client.Size())
    {
        m_backBuffer.DeleteObject();
        m_backBuffer.CreateCompatibleBitmap(&screen, client.Width(), client.Height());
        m_backBufferSize = client.Size();
    }

    CDC buffer;
    buffer.CreateCompatibleDC(&screen);
    CBitmap* oldBitmap = buffer.SelectObject(&m_backBuffer);
    buffer.IntersectClipRect(&dirty);
    DrawCanvas(buffer, dirty);
    screen.BitBlt(dirty.left, dirty.top, dirty.Width(), dirty.Height(), &buffer, dirty.left, dirty.top, SRCCOPY);
    buffer.SelectObject(oldBitmap);
}

void CCanvasView::DrawCanvas(CDC& dc, const CRect& dirty) const
{
    dc.FillSolidRect(&dirty, kWorkspaceColor);

    // 다시 그릴 화면 영역에 해당하는 그림 부분만 확대해서 옮긴다.
    CRect visible = m_document.Image().Bounds();
    if (m_zoom >= 1.0)
    {
        visible = CRect(ClientToImage(dirty.TopLeft()), ClientToImage(dirty.BottomRight()) + CPoint(1, 1));
    }

    const int saved = dc.SaveDC();
    dc.IntersectClipRect(ImageToClient(m_document.Image().Bounds())); // 떠 있는 이미지도 캔버스 안에서만 보인다.
    DrawPixels(dc, m_document.Image(), CPoint(0, 0), visible);
    if (m_document.IsFloating())
    {
        DrawPixels(dc, m_document.FloatingImage(), m_document.Selection().TopLeft(), visible);
    }
    if (!m_binaryImage.IsEmpty())
    {
        DrawPixels(dc, m_binaryImage, CPoint(m_inspection->roi.x, m_inspection->roi.y), visible);
    }
    if (m_showGrid && m_zoom >= kMinZoomForGrid)
    {
        DrawGrid(dc, visible);
    }
    dc.RestoreDC(saved);

    DrawDefects(dc, dirty);
    if (m_document.HasSelection())
    {
        DrawDashedFrame(dc, ImageToClient(m_document.Selection()));
    }
    m_tool->DrawOverlay(dc);
    DrawHandles(dc);
}

void CCanvasView::DrawPixels(CDC& dc, const DibImage& image, CPoint position, const CRect& visible) const
{
    CRect part;
    if (!part.IntersectRect(CRect(position, image.Size()), visible))
    {
        return;
    }
    const CRect target = ImageToClient(part);
    DibDC source(image);
    dc.SetStretchBltMode(m_zoom < 1.0 ? HALFTONE : COLORONCOLOR);
    dc.SetBrushOrg(0, 0);
    dc.StretchBlt(target.left, target.top, target.Width(), target.Height(), &source, part.left - position.x,
        part.top - position.y, part.Width(), part.Height(), SRCCOPY);
}

void CCanvasView::DrawGrid(CDC& dc, const CRect& visible) const
{
    CPen pen(PS_SOLID, 1, RGB(160, 160, 160));
    CPen* oldPen = dc.SelectObject(&pen);
    const CRect area = ImageToClient(visible);
    for (int x = visible.left; x <= visible.right; ++x)
    {
        const int clientX = ImageToClient(CPoint(x, 0)).x;
        dc.MoveTo(clientX, area.top);
        dc.LineTo(clientX, area.bottom);
    }
    for (int y = visible.top; y <= visible.bottom; ++y)
    {
        const int clientY = ImageToClient(CPoint(0, y)).y;
        dc.MoveTo(area.left, clientY);
        dc.LineTo(area.right, clientY);
    }
    dc.SelectObject(oldPen);
}

void CCanvasView::DrawDashedFrame(CDC& dc, const CRect& rc) const
{
    // 어떤 그림 위에서도 보이도록 흰 선 위에 검은 점선을 겹친다.
    Gdiplus::Graphics graphics(dc.GetSafeHdc());
    const float thickness = static_cast<float>(Scale(1));
    const Gdiplus::Pen white(Gdiplus::Color(255, 255, 255), thickness);
    Gdiplus::Pen black(Gdiplus::Color(0, 0, 0), thickness);
    black.SetDashStyle(Gdiplus::DashStyleDash);

    const Gdiplus::Rect frame(rc.left, rc.top, std::max(0, rc.Width() - 1), std::max(0, rc.Height() - 1));
    graphics.DrawRectangle(&white, frame);
    graphics.DrawRectangle(&black, frame);
}

void CCanvasView::DrawDefects(CDC& dc, const CRect& dirty) const
{
    if (m_inspection == nullptr)
    {
        return;
    }

    CFont font;
    font.CreateFont(-Scale(12), 0, 0, 0, FW_BOLD, FALSE, FALSE, 0, DEFAULT_CHARSET, OUT_DEFAULT_PRECIS,
        CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_DONTCARE, L"Segoe UI");
    CPen normalPen(PS_INSIDEFRAME, Scale(1), kDefectColor);
    CPen highlightPen(PS_INSIDEFRAME, Scale(2), kHighlightColor);

    const int saved = dc.SaveDC();
    dc.SelectObject(&font);
    dc.SelectStockObject(NULL_BRUSH);
    dc.SetTextColor(RGB(255, 255, 255));

    for (int i = 0; i < static_cast<int>(m_inspection->defects.size()); ++i)
    {
        const core::Blob& defect = m_inspection->defects[i];
        const bool highlighted = i == m_highlighted;

        // 결함 픽셀을 가리지 않도록 상자를 바깥쪽에 그린다.
        CRect box = ImageToClient(ToCRect(defect.box));
        box.InflateRect(Scale(3), Scale(3));
        CRect withLabel = box;
        withLabel.InflateRect(Scale(50), Scale(20));
        CRect overlap;
        if (!overlap.IntersectRect(&withLabel, &dirty))
        {
            continue; // 결함이 아주 많아도 다시 그릴 곳에 있는 것만 그린다.
        }

        dc.SelectObject(highlighted ? &highlightPen : &normalPen);
        dc.Rectangle(&box);

        // 무게 중심은 픽셀 가운데를 기준으로 한 값이므로 0.5를 더해 화면 위치로 바꾼다.
        const CPoint origin = ImageToClient(CPoint(0, 0));
        const CPoint center(origin.x + static_cast<int>((defect.centerX + 0.5) * m_zoom),
            origin.y + static_cast<int>((defect.centerY + 0.5) * m_zoom));
        const int arm = Scale(4);
        dc.MoveTo(center.x - arm, center.y);
        dc.LineTo(center.x + arm + 1, center.y);
        dc.MoveTo(center.x, center.y - arm);
        dc.LineTo(center.x, center.y + arm + 1);

        CString number;
        number.Format(L"%d", i + 1);
        const CSize text = dc.GetTextExtent(number);
        CRect label(CPoint(box.left, box.top - text.cy), CSize(text.cx + Scale(6), text.cy));
        if (label.top < 0)
        {
            label.MoveToY(box.bottom); // 위쪽에 자리가 없으면 상자 아래에 붙인다.
        }
        dc.FillSolidRect(&label, highlighted ? kHighlightColor : kDefectColor);
        dc.DrawText(number, &label, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
    }
    dc.RestoreDC(saved);
}

void CCanvasView::DrawHandles(CDC& dc) const
{
    CPen pen(PS_SOLID, 1, RGB(90, 90, 90));
    CBrush brush(RGB(255, 255, 255));
    CPen* oldPen = dc.SelectObject(&pen);
    CBrush* oldBrush = dc.SelectObject(&brush);
    for (const Handle handle : { Handle::Right, Handle::Bottom, Handle::Corner })
    {
        dc.Rectangle(HandleRect(handle));
    }
    dc.SelectObject(oldBrush);
    dc.SelectObject(oldPen);

    if (m_drag == Drag::Resize)
    {
        DrawDashedFrame(dc, ImageToClient(CRect(CPoint(0, 0), m_newSize)));
    }
}
