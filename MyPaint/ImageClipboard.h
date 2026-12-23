#pragma once

#include "DibImage.h"

// Windows 클립보드로 그림 주고받기. 다른 프로그램(그림판, Word 등)과도 통한다.
namespace ImageClipboard
{

bool HasImage();
bool Copy(HWND owner, const DibImage& image);
bool Paste(HWND owner, DibImage& image);

} // namespace ImageClipboard
