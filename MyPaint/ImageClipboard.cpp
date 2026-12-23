#include "pch.h"
#include "ImageClipboard.h"

#ifdef _DEBUG
#define new DEBUG_NEW
#endif

namespace
{

// 클립보드는 한 번에 한 프로그램만 열 수 있으므로, 빠져나갈 때 반드시 닫는다.
class OpenedClipboard
{
public:
    explicit OpenedClipboard(HWND owner) : m_opened(::OpenClipboard(owner) != FALSE) {}
    ~OpenedClipboard()
    {
        if (m_opened)
        {
            ::CloseClipboard();
        }
    }
    OpenedClipboard(const OpenedClipboard&) = delete;
    OpenedClipboard& operator=(const OpenedClipboard&) = delete;

    explicit operator bool() const { return m_opened; }

private:
    bool m_opened;
};

} // namespace

bool ImageClipboard::HasImage()
{
    return ::IsClipboardFormatAvailable(CF_BITMAP) != FALSE; // CF_DIB만 있어도 Windows가 변환해 준다.
}

bool ImageClipboard::Copy(HWND owner, const DibImage& image)
{
    // CF_DIB 형식: BITMAPINFOHEADER 바로 뒤에 픽셀이 온다. 호환성이 좋은 아래에서 위 순서로 담는다.
    const HGLOBAL memory = ::GlobalAlloc(GMEM_MOVEABLE, sizeof(BITMAPINFOHEADER) + image.ByteCount());
    if (memory == nullptr)
    {
        return false;
    }
    auto* header = static_cast<BITMAPINFOHEADER*>(::GlobalLock(memory));
    if (header == nullptr)
    {
        ::GlobalFree(memory);
        return false;
    }
    *header = {};
    header->biSize = sizeof(BITMAPINFOHEADER);
    header->biWidth = image.Width();
    header->biHeight = image.Height();
    header->biPlanes = 1;
    header->biBitCount = 32;
    header->biCompression = BI_RGB;
    header->biSizeImage = static_cast<DWORD>(image.ByteCount());

    auto* pixels = reinterpret_cast<core::Pixel*>(header + 1);
    const core::ConstImageView view = image.View();
    for (int y = view.height - 1; y >= 0; --y)
    {
        std::memcpy(pixels, view.Row(y), static_cast<size_t>(view.width) * sizeof(core::Pixel));
        pixels += view.width;
    }
    ::GlobalUnlock(memory);

    const OpenedClipboard clipboard(owner);
    if (clipboard && ::EmptyClipboard() && ::SetClipboardData(CF_DIB, memory) != nullptr)
    {
        return true; // 이제 메모리는 클립보드가 관리한다.
    }
    ::GlobalFree(memory);
    return false;
}

bool ImageClipboard::Paste(HWND owner, DibImage& image)
{
    const OpenedClipboard clipboard(owner);
    if (!clipboard)
    {
        return false;
    }
    const auto bitmap = static_cast<HBITMAP>(::GetClipboardData(CF_BITMAP));
    BITMAP info{};
    if (bitmap == nullptr || ::GetObject(bitmap, sizeof(info), &info) == 0
        || !DibImage::IsValidSize(info.bmWidth, info.bmHeight))
    {
        return false;
    }

    DibImage pasted(info.bmWidth, info.bmHeight, RGB(255, 255, 255));
    {
        CDC source;
        source.CreateCompatibleDC(nullptr);
        const HGDIOBJ previous = ::SelectObject(source.GetSafeHdc(), bitmap);
        DibDC target(pasted);
        target.BitBlt(0, 0, info.bmWidth, info.bmHeight, &source, 0, 0, SRCCOPY);
        ::SelectObject(source.GetSafeHdc(), previous);
    }
    image = std::move(pasted);
    return true;
}
