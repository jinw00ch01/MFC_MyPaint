#pragma once

#include "DibImage.h"

// 그림 파일 읽기와 쓰기 (GDI+ 사용).
namespace ImageFile
{

extern const wchar_t* const kOpenFilter; // CFileDialog에 넘기는 형식 목록
extern const wchar_t* const kSaveFilter;

// 저장할 수 있는 확장자(bmp, png, jpg, jpeg)인지.
bool CanSaveAs(const CString& path);

// 실패하면 false를 돌려주고 error에 사용자에게 보여 줄 이유를 적는다.
bool Load(const CString& path, DibImage& image, CString& error);
bool Save(const CString& path, const DibImage& image, CString& error);

} // namespace ImageFile
