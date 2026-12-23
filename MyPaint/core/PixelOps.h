#pragma once

// 픽셀을 직접 다루는 그림 연산: 채우기, 붓 찍기, 회전과 대칭.

#include "ImageView.h"

namespace core
{

// (x, y)와 같은 색으로 상하좌우가 이어진 영역을 color로 채운다.
// 바뀐 픽셀을 모두 포함하는 사각형을 돌려준다. 바뀐 것이 없으면 빈 사각형이다.
Rect FloodFill(const ImageView& image, int x, int y, Pixel color);

enum class BrushTip
{
    Round,
    Square,
};

// 지름(또는 한 변)이 size인 붓을 두 점 사이의 선을 따라 찍는다. 두 끝점을 모두 포함한다.
void StampLine(const ImageView& image, int x0, int y0, int x1, int y1, int size, BrushTip tip, Pixel color);

enum class Transform
{
    RotateRight,     // 시계 방향 90도
    RotateLeft,      // 반시계 방향 90도
    Rotate180,
    FlipHorizontal,  // 좌우 대칭
    FlipVertical,    // 상하 대칭
};

// 90도 회전이면 결과의 가로와 세로가 뒤바뀐다.
bool SwapsSides(Transform transform);

// source를 변환해 target에 쓴다. target은 변환 뒤의 크기로 미리 만들어 두어야 한다.
void ApplyTransform(const ConstImageView& source, const ImageView& target, Transform transform);

} // namespace core
