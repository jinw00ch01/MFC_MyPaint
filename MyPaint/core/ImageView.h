#pragma once

// 픽셀 메모리를 가리키는 뷰와 기본 자료형.
// core 폴더의 코드는 C++ 표준 라이브러리만 쓰고, MFC와 Windows 헤더를 포함하지 않는다.

#include <cstddef>
#include <cstdint>

namespace core
{

// 픽셀 하나는 0x00RRGGBB이다. 메모리에는 파랑, 초록, 빨강, 사용 안 함 순서로 놓인다.
// Windows의 32비트 DIB와 배치가 같아서 화면에 그리는 그림을 복사 없이 바로 다룰 수 있다.
using Pixel = std::uint32_t;

// 맨 위 바이트는 색이 아니므로 비교할 때는 항상 이 마스크를 씌운다.
constexpr Pixel kRgbMask = 0x00FFFFFF;

constexpr Pixel MakePixel(int red, int green, int blue)
{
    return (static_cast<Pixel>(red) << 16) | (static_cast<Pixel>(green) << 8) | static_cast<Pixel>(blue);
}

constexpr int RedOf(Pixel pixel) { return static_cast<int>((pixel >> 16) & 0xFF); }
constexpr int GreenOf(Pixel pixel) { return static_cast<int>((pixel >> 8) & 0xFF); }
constexpr int BlueOf(Pixel pixel) { return static_cast<int>(pixel & 0xFF); }

struct Rect
{
    int x = 0;
    int y = 0;
    int width = 0;
    int height = 0;

    bool IsEmpty() const { return width <= 0 || height <= 0; }
};

// 픽셀 메모리를 소유하지 않고 가리키기만 한다.
// 한 행의 길이가 width와 같다고 가정한다(32비트 DIB는 행 끝에 남는 바이트가 없다).
template <typename T>
struct BasicImageView
{
    T* pixels = nullptr;
    int width = 0;
    int height = 0;

    T* Row(int y) const { return pixels + static_cast<std::ptrdiff_t>(y) * width; }
    T& At(int x, int y) const { return Row(y)[x]; }
    bool Contains(int x, int y) const { return x >= 0 && y >= 0 && x < width && y < height; }
};

using ImageView = BasicImageView<Pixel>;
using ConstImageView = BasicImageView<const Pixel>;

} // namespace core
