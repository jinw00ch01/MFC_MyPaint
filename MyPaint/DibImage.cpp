#include "pch.h"
#include "DibImage.h"

#ifdef _DEBUG
#define new DEBUG_NEW
#endif

namespace
{

HBITMAP CreateDib(int width, int height, core::Pixel*& pixels)
{
    BITMAPINFO info{};
    info.bmiHeader.biSize = sizeof(info.bmiHeader);
    info.bmiHeader.biWidth = width;
    info.bmiHeader.biHeight = -height; // 음수면 첫 행이 그림의 맨 위다.
    info.bmiHeader.biPlanes = 1;
    info.bmiHeader.biBitCount = 32;
    info.bmiHeader.biCompression = BI_RGB;

    void* memory = nullptr;
    const HBITMAP bitmap = ::CreateDIBSection(nullptr, &info, DIB_RGB_COLORS, &memory, nullptr, 0);
    if (bitmap == nullptr || memory == nullptr)
    {
        AfxThrowMemoryException();
    }
    pixels = static_cast<core::Pixel*>(memory);
    return bitmap;
}

} // namespace

core::Pixel ToPixel(COLORREF color)
{
    return core::MakePixel(GetRValue(color), GetGValue(color), GetBValue(color));
}

COLORREF ToColorRef(core::Pixel pixel)
{
    return RGB(core::RedOf(pixel), core::GreenOf(pixel), core::BlueOf(pixel));
}

bool DibImage::IsValidSize(long long width, long long height)
{
    return width >= 1 && height >= 1 && width <= kMaxSide && height <= kMaxSide && width * height <= kMaxPixels;
}

DibImage::DibImage(int width, int height, COLORREF color)
{
    m_bitmap = CreateDib(width, height, m_pixels);
    m_width = width;
    m_height = height;
    std::fill_n(m_pixels, static_cast<size_t>(width) * height, ToPixel(color));
}

DibImage::DibImage(const DibImage& other)
{
    if (!other.IsEmpty())
    {
        m_bitmap = CreateDib(other.m_width, other.m_height, m_pixels);
        m_width = other.m_width;
        m_height = other.m_height;
        std::memcpy(m_pixels, other.m_pixels, ByteCount());
    }
}

DibImage::DibImage(DibImage&& other) noexcept
{
    Swap(other);
}

DibImage& DibImage::operator=(DibImage other) noexcept
{
    Swap(other);
    return *this;
}

DibImage::~DibImage()
{
    if (m_bitmap != nullptr)
    {
        ::DeleteObject(m_bitmap);
    }
}

void DibImage::Swap(DibImage& other) noexcept
{
    std::swap(m_bitmap, other.m_bitmap);
    std::swap(m_pixels, other.m_pixels);
    std::swap(m_width, other.m_width);
    std::swap(m_height, other.m_height);
}

void DibImage::FillRect(const CRect& rc, COLORREF color)
{
    CRect area;
    if (!area.IntersectRect(rc, Bounds()))
    {
        return;
    }
    const core::ImageView view = View();
    for (int y = area.top; y < area.bottom; ++y)
    {
        std::fill_n(view.Row(y) + area.left, area.Width(), ToPixel(color));
    }
}

void DibImage::Paste(const DibImage& source, const CRect& sourceRect, CPoint position)
{
    CRect part;
    if (!part.IntersectRect(sourceRect, source.Bounds()))
    {
        return;
    }
    // 원본 좌표에 offset을 더하면 이 이미지의 좌표가 된다.
    const CPoint offset = position - sourceRect.TopLeft();
    CRect target;
    if (!target.IntersectRect(part + offset, Bounds()))
    {
        return;
    }

    const core::ConstImageView from = source.View();
    const core::ImageView to = View();
    for (int y = target.top; y < target.bottom; ++y)
    {
        std::memcpy(to.Row(y) + target.left, from.Row(y - offset.y) + (target.left - offset.x),
            static_cast<size_t>(target.Width()) * sizeof(core::Pixel));
    }
}

DibImage DibImage::Extract(const CRect& rc, COLORREF background) const
{
    DibImage result(rc.Width(), rc.Height(), background);
    result.Paste(*this, rc, CPoint(0, 0));
    return result;
}

DibImage DibImage::Transformed(core::Transform transform) const
{
    const bool swaps = core::SwapsSides(transform);
    DibImage result(swaps ? m_height : m_width, swaps ? m_width : m_height, RGB(255, 255, 255));
    core::ApplyTransform(View(), result.View(), transform);
    return result;
}

DibImage DibImage::Scaled(CSize size) const
{
    DibImage result(size.cx, size.cy, RGB(255, 255, 255));
    {
        DibDC dc(result);
        Gdiplus::Bitmap source(m_width, m_height, m_width * static_cast<int>(sizeof(core::Pixel)), PixelFormat32bppRGB,
            reinterpret_cast<BYTE*>(m_pixels));
        Gdiplus::Graphics graphics(dc.GetSafeHdc());
        graphics.SetInterpolationMode(Gdiplus::InterpolationModeHighQualityBicubic);
        graphics.SetPixelOffsetMode(Gdiplus::PixelOffsetModeHalf);

        // 가장자리에서 그림 밖의 빈 픽셀이 섞여 들어오지 않게 한다.
        Gdiplus::ImageAttributes attributes;
        attributes.SetWrapMode(Gdiplus::WrapModeTileFlipXY);
        graphics.DrawImage(&source, Gdiplus::Rect(0, 0, size.cx, size.cy), 0, 0, m_width, m_height, Gdiplus::UnitPixel,
            &attributes);
    }
    return result;
}

bool DibImage::HasSamePixels(const DibImage& other) const
{
    return Size() == other.Size() && (IsEmpty() || std::memcmp(m_pixels, other.m_pixels, ByteCount()) == 0);
}

DibDC::DibDC(const DibImage& image)
{
    if (!CreateCompatibleDC(nullptr))
    {
        AfxThrowResourceException();
    }
    m_previousBitmap = ::SelectObject(GetSafeHdc(), image.Handle());
}

DibDC::~DibDC()
{
    ::GdiFlush();
    ::SelectObject(GetSafeHdc(), m_previousBitmap);
}
