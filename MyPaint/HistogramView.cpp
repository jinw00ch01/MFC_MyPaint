#include "pch.h"
#include "HistogramView.h"

#ifdef _DEBUG
#define new DEBUG_NEW
#endif

BEGIN_MESSAGE_MAP(CHistogramView, CStatic)
    ON_WM_PAINT()
    ON_WM_ERASEBKGND()
END_MESSAGE_MAP()

void CHistogramView::SetData(const core::InspectionResult& result, core::DefectPolarity polarity)
{
    m_histogram = result.histogram;
    m_threshold = result.hasContrast ? result.threshold : -1;
    m_polarity = polarity;
    Invalidate(FALSE);
}

BOOL CHistogramView::OnEraseBkgnd(CDC* /*dc*/)
{
    return TRUE;
}

void CHistogramView::OnPaint()
{
    CPaintDC screen(this);
    CRect client;
    GetClientRect(&client);

    CDC dc;
    dc.CreateCompatibleDC(&screen);
    CBitmap bitmap;
    bitmap.CreateCompatibleBitmap(&screen, client.Width(), client.Height());
    CBitmap* oldBitmap = dc.SelectObject(&bitmap);
    dc.FillSolidRect(&client, RGB(255, 255, 255));

    // 배경 봉우리가 결함보다 수백 배 높으므로 제곱근으로 눌러 작은 봉우리도 보이게 한다.
    const int highest = *std::max_element(m_histogram.begin(), m_histogram.end());
    if (highest > 0)
    {
        const double scale = client.Height() * 0.95 / std::sqrt(static_cast<double>(highest));
        for (int x = 0; x < client.Width(); ++x)
        {
            const int first = x * 256 / client.Width();
            const int last = std::max(first + 1, (x + 1) * 256 / client.Width());
            const int count = *std::max_element(m_histogram.begin() + first, m_histogram.begin() + last);
            if (count == 0)
            {
                continue;
            }
            const bool isDefect =
                m_threshold >= 0 && (m_polarity == core::DefectPolarity::Dark) == (first <= m_threshold);
            const int height = std::max(1, static_cast<int>(std::sqrt(static_cast<double>(count)) * scale));
            dc.FillSolidRect(x, client.Height() - height, 1, height,
                isDefect ? RGB(230, 0, 35) : RGB(120, 130, 145));
        }
    }
    if (m_threshold >= 0)
    {
        const int thickness = std::max(1, static_cast<int>(::GetDpiForWindow(m_hWnd)) / 96);
        const int x = (2 * m_threshold + 1) * client.Width() / 512;
        dc.FillSolidRect(x, 0, thickness, client.Height(), RGB(0, 102, 255));
    }

    CBrush border(RGB(160, 160, 160));
    dc.FrameRect(&client, &border);
    screen.BitBlt(0, 0, client.Width(), client.Height(), &dc, 0, 0, SRCCOPY);
    dc.SelectObject(oldBitmap);
}
