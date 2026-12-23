#pragma once

#include "core/ImageView.h"
#include "core/PixelOps.h"

// 32비트 픽셀 이미지. 값처럼 복사하고 옮길 수 있다.
//  - GDI로 그릴 때:        DibDC dc(image); dc.Ellipse(...);
//  - 픽셀을 직접 다룰 때:   core::FloodFill(image.View(), ...);
class DibImage
{
public:
    DibImage() = default;
    DibImage(int width, int height, COLORREF color);
    DibImage(const DibImage& other);
    DibImage(DibImage&& other) noexcept;
    DibImage& operator=(DibImage other) noexcept;
    ~DibImage();

    // 메모리가 부족하지 않도록 다룰 수 있는 크기를 제한한다.
    static constexpr int kMaxSide = 16000;
    static constexpr long long kMaxPixels = 64LL * 1000 * 1000;
    static bool IsValidSize(long long width, long long height);

    bool IsEmpty() const { return m_bitmap == nullptr; }
    int Width() const { return m_width; }
    int Height() const { return m_height; }
    CSize Size() const { return CSize(m_width, m_height); }
    CRect Bounds() const { return CRect(0, 0, m_width, m_height); }
    size_t ByteCount() const { return static_cast<size_t>(m_width) * m_height * sizeof(core::Pixel); }
    HBITMAP Handle() const { return m_bitmap; }

    core::ImageView View() { return { m_pixels, m_width, m_height }; }
    core::ConstImageView View() const { return { m_pixels, m_width, m_height }; }

    void FillRect(const CRect& rc, COLORREF color);
    // source의 sourceRect 부분을 position에 복사한다. 이미지 밖으로 나가는 부분은 버린다.
    void Paste(const DibImage& source, const CRect& sourceRect, CPoint position);
    void Paste(const DibImage& source, CPoint position) { Paste(source, source.Bounds(), position); }

    // rc 부분을 떼어 낸 새 이미지. 이미지 밖은 background로 채운다.
    DibImage Extract(const CRect& rc, COLORREF background) const;
    DibImage Transformed(core::Transform transform) const;
    DibImage Scaled(CSize size) const;

    bool HasSamePixels(const DibImage& other) const;

private:
    void Swap(DibImage& other) noexcept;

    HBITMAP m_bitmap = nullptr; // DIB 섹션. GDI와 m_pixels가 같은 메모리를 본다.
    core::Pixel* m_pixels = nullptr;
    int m_width = 0;
    int m_height = 0;
};

// 이미지에 GDI로 그리기 위한 메모리 DC.
// GDI는 그리기를 모아서 처리하므로, 없어질 때 GdiFlush로 끝내 두어야 픽셀을 바로 읽을 수 있다.
class DibDC : public CDC
{
public:
    explicit DibDC(const DibImage& image);
    ~DibDC() override;

private:
    HGDIOBJ m_previousBitmap = nullptr;
};

core::Pixel ToPixel(COLORREF color);
COLORREF ToColorRef(core::Pixel pixel);
