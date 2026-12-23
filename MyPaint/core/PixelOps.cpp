#include "PixelOps.h"

#include <algorithm>
#include <cstdlib>
#include <vector>

namespace core
{

Rect FloodFill(const ImageView& image, int x, int y, Pixel color)
{
    if (!image.Contains(x, y))
    {
        return {};
    }

    const Pixel target = image.At(x, y) & kRgbMask;
    const Pixel fill = color & kRgbMask;
    if (target == fill)
    {
        return {};
    }

    const auto isTarget = [target](Pixel pixel) { return (pixel & kRgbMask) == target; };

    struct Seed
    {
        int x;
        int y;
    };
    std::vector<Seed> seeds{ { x, y } };

    int minX = x;
    int maxX = x;
    int minY = y;
    int maxY = y;

    // 픽셀 하나씩이 아니라 가로 구간 단위로 채운다. 재귀 대신 스택을 써서 넓은 영역에서도 안전하다.
    while (!seeds.empty())
    {
        const Seed seed = seeds.back();
        seeds.pop_back();

        Pixel* row = image.Row(seed.y);
        if (!isTarget(row[seed.x]))
        {
            continue; // 다른 구간을 채울 때 이미 채워졌다.
        }

        int left = seed.x;
        while (left > 0 && isTarget(row[left - 1]))
        {
            --left;
        }
        int right = seed.x;
        while (right + 1 < image.width && isTarget(row[right + 1]))
        {
            ++right;
        }
        std::fill(row + left, row + right + 1, fill);

        minX = std::min(minX, left);
        maxX = std::max(maxX, right);
        minY = std::min(minY, seed.y);
        maxY = std::max(maxY, seed.y);

        // 바로 위와 아래 행에서 이어지는 구간마다 시작점을 하나씩 넣는다.
        for (const int nextY : { seed.y - 1, seed.y + 1 })
        {
            if (nextY < 0 || nextY >= image.height)
            {
                continue;
            }
            const Pixel* next = image.Row(nextY);
            for (int i = left; i <= right; ++i)
            {
                const bool startsRun = isTarget(next[i]) && (i == left || !isTarget(next[i - 1]));
                if (startsRun)
                {
                    seeds.push_back({ i, nextY });
                }
            }
        }
    }

    return { minX, minY, maxX - minX + 1, maxY - minY + 1 };
}

namespace
{

// 붓 모양의 한 행. 붓 중심에서 dy만큼 떨어진 행에서 left부터 right까지 칠한다.
struct TipRow
{
    int dy;
    int left;
    int right;
};

std::vector<TipRow> MakeTip(int size, BrushTip tip)
{
    // 짝수 크기에서는 중심이 픽셀 사이에 놓이므로, 두 배로 늘린 좌표에서 거리를 잰다.
    const int first = -(size - 1) / 2;
    const int last = first + size - 1;
    const int doubledCenter = first + last;

    std::vector<TipRow> rows;
    for (int dy = first; dy <= last; ++dy)
    {
        if (tip == BrushTip::Square)
        {
            rows.push_back({ dy, first, last });
            continue;
        }

        const int distanceY = 2 * dy - doubledCenter;
        int left = 0;
        while (left > first)
        {
            const int distanceX = 2 * (left - 1) - doubledCenter;
            if (distanceX * distanceX + distanceY * distanceY > size * size)
            {
                break;
            }
            --left;
        }
        rows.push_back({ dy, left, doubledCenter - left });
    }
    return rows;
}

void StampTip(const ImageView& image, const std::vector<TipRow>& rows, int x, int y, Pixel color)
{
    for (const TipRow& tipRow : rows)
    {
        const int py = y + tipRow.dy;
        if (py < 0 || py >= image.height)
        {
            continue;
        }
        const int left = std::max(0, x + tipRow.left);
        const int right = std::min(image.width - 1, x + tipRow.right);
        if (left <= right)
        {
            Pixel* row = image.Row(py);
            std::fill(row + left, row + right + 1, color);
        }
    }
}

} // namespace

void StampLine(const ImageView& image, int x0, int y0, int x1, int y1, int size, BrushTip tip, Pixel color)
{
    const std::vector<TipRow> rows = MakeTip(std::max(1, size), tip);
    const Pixel fill = color & kRgbMask;

    // 브레젠험 직선 알고리즘으로 지나가는 점마다 붓을 찍는다.
    const int dx = std::abs(x1 - x0);
    const int dy = -std::abs(y1 - y0);
    const int stepX = x0 < x1 ? 1 : -1;
    const int stepY = y0 < y1 ? 1 : -1;
    int error = dx + dy;
    int x = x0;
    int y = y0;

    while (true)
    {
        StampTip(image, rows, x, y, fill);
        if (x == x1 && y == y1)
        {
            break;
        }
        const int doubled = 2 * error;
        if (doubled >= dy)
        {
            error += dy;
            x += stepX;
        }
        if (doubled <= dx)
        {
            error += dx;
            y += stepY;
        }
    }
}

bool SwapsSides(Transform transform)
{
    return transform == Transform::RotateRight || transform == Transform::RotateLeft;
}

void ApplyTransform(const ConstImageView& source, const ImageView& target, Transform transform)
{
    const int lastX = source.width - 1;
    const int lastY = source.height - 1;

    // 결과 픽셀 (x, y)가 원본의 어느 픽셀에서 오는지 거꾸로 찾는다.
    for (int y = 0; y < target.height; ++y)
    {
        Pixel* row = target.Row(y);
        for (int x = 0; x < target.width; ++x)
        {
            switch (transform)
            {
            case Transform::RotateRight:
                row[x] = source.At(y, lastY - x);
                break;
            case Transform::RotateLeft:
                row[x] = source.At(lastX - y, x);
                break;
            case Transform::Rotate180:
                row[x] = source.At(lastX - x, lastY - y);
                break;
            case Transform::FlipHorizontal:
                row[x] = source.At(lastX - x, y);
                break;
            case Transform::FlipVertical:
                row[x] = source.At(x, lastY - y);
                break;
            }
        }
    }
}

} // namespace core
