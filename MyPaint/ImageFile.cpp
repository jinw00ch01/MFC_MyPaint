#include "pch.h"
#include "ImageFile.h"

#include <memory>
#include <vector>

#ifdef _DEBUG
#define new DEBUG_NEW
#endif

namespace ImageFile
{

const wchar_t* const kOpenFilter =
    L"그림 파일 (*.bmp;*.png;*.jpg;*.jpeg;*.gif;*.tif;*.tiff)|*.bmp;*.png;*.jpg;*.jpeg;*.gif;*.tif;*.tiff|"
    L"모든 파일 (*.*)|*.*||";

const wchar_t* const kSaveFilter =
    L"PNG (*.png)|*.png|JPEG (*.jpg;*.jpeg)|*.jpg;*.jpeg|24비트 비트맵 (*.bmp)|*.bmp||";

namespace
{

CString ExtensionOf(const CString& path)
{
    CString extension = ::PathFindExtension(path);
    extension.MakeLower();
    return extension;
}

const wchar_t* MimeTypeFor(const CString& extension)
{
    if (extension == L".png")
    {
        return L"image/png";
    }
    if (extension == L".jpg" || extension == L".jpeg")
    {
        return L"image/jpeg";
    }
    if (extension == L".bmp")
    {
        return L"image/bmp";
    }
    return nullptr;
}

bool FindEncoder(const wchar_t* mimeType, CLSID& id)
{
    UINT count = 0;
    UINT bytes = 0;
    if (Gdiplus::GetImageEncodersSize(&count, &bytes) != Gdiplus::Ok || bytes == 0)
    {
        return false;
    }

    // 배열 뒤에 문자열까지 한 덩어리로 담기므로 개수가 아니라 바이트 수로 잡는다.
    std::vector<BYTE> buffer(bytes);
    auto* codecs = reinterpret_cast<Gdiplus::ImageCodecInfo*>(buffer.data());
    if (Gdiplus::GetImageEncoders(count, bytes, codecs) != Gdiplus::Ok)
    {
        return false;
    }
    for (UINT i = 0; i < count; ++i)
    {
        if (wcscmp(codecs[i].MimeType, mimeType) == 0)
        {
            id = codecs[i].Clsid;
            return true;
        }
    }
    return false;
}

// 휴대전화 사진은 돌려 찍은 방향을 EXIF에만 적어 두므로 그 값에 맞춰 바로 세운다.
void ApplyExifOrientation(Gdiplus::Image& image)
{
    const UINT size = image.GetPropertyItemSize(PropertyTagOrientation);
    if (size == 0)
    {
        return;
    }
    std::vector<BYTE> buffer(size);
    auto* item = reinterpret_cast<Gdiplus::PropertyItem*>(buffer.data());
    if (image.GetPropertyItem(PropertyTagOrientation, size, item) != Gdiplus::Ok || item->type != PropertyTagTypeShort
        || item->length < sizeof(USHORT))
    {
        return;
    }

    switch (*static_cast<const USHORT*>(item->value))
    {
    case 2: image.RotateFlip(Gdiplus::RotateNoneFlipX); break;
    case 3: image.RotateFlip(Gdiplus::Rotate180FlipNone); break;
    case 4: image.RotateFlip(Gdiplus::Rotate180FlipX); break;
    case 5: image.RotateFlip(Gdiplus::Rotate90FlipX); break;
    case 6: image.RotateFlip(Gdiplus::Rotate90FlipNone); break;
    case 7: image.RotateFlip(Gdiplus::Rotate270FlipX); break;
    case 8: image.RotateFlip(Gdiplus::Rotate270FlipNone); break;
    default: break;
    }
}

// path와 같은 폴더에 아직 없는 이름으로 빈 임시 파일을 만든다. 실패하면 빈 문자열을 돌려준다.
CString CreateTemporaryFileFor(const CString& path)
{
    CString folder(path);
    ::PathRemoveFileSpec(folder.GetBuffer());
    folder.ReleaseBuffer();

    wchar_t name[MAX_PATH]{};
    return ::GetTempFileName(folder.IsEmpty() ? L"." : folder.GetString(), L"mpt", 0, name) != 0 ? CString(name) : CString();
}

} // namespace

bool CanSaveAs(const CString& path)
{
    return MimeTypeFor(ExtensionOf(path)) != nullptr;
}

bool Load(const CString& path, DibImage& image, CString& error)
{
    // GDI+는 Bitmap이 살아 있는 동안 파일을 잠근다. 픽셀을 옮겨 담고 바로 닫는다.
    Gdiplus::Bitmap file(path);
    if (file.GetLastStatus() != Gdiplus::Ok)
    {
        error = L"파일이 없거나, 손상되었거나, 지원하지 않는 형식입니다.";
        return false;
    }
    ApplyExifOrientation(file);

    const int width = static_cast<int>(file.GetWidth());
    const int height = static_cast<int>(file.GetHeight());
    if (!DibImage::IsValidSize(width, height))
    {
        error.Format(L"그림이 너무 큽니다(%d × %d).\n한 변은 %d픽셀, 전체는 %lld만 픽셀까지 열 수 있습니다.", width, height,
            DibImage::kMaxSide, DibImage::kMaxPixels / 10000);
        return false;
    }

    // 투명한 부분은 흰 바탕 위에 겹친다.
    DibImage loaded(width, height, RGB(255, 255, 255));
    {
        DibDC dc(loaded);
        Gdiplus::Graphics graphics(dc.GetSafeHdc());
        graphics.SetInterpolationMode(Gdiplus::InterpolationModeNearestNeighbor);
        graphics.SetPixelOffsetMode(Gdiplus::PixelOffsetModeHalf);
        // 파일에 적힌 DPI를 무시하고 픽셀을 1:1로 옮긴다.
        const Gdiplus::Rect target(0, 0, width, height);
        if (graphics.DrawImage(&file, target, 0, 0, width, height, Gdiplus::UnitPixel) != Gdiplus::Ok)
        {
            error = L"그림 데이터를 읽지 못했습니다. 파일이 손상되었을 수 있습니다.";
            return false;
        }
    }
    image = std::move(loaded);
    return true;
}

bool Save(const CString& path, const DibImage& image, CString& error)
{
    const wchar_t* mimeType = MimeTypeFor(ExtensionOf(path));
    CLSID encoder{};
    if (mimeType == nullptr || !FindEncoder(mimeType, encoder))
    {
        error = L"BMP, PNG, JPG 형식으로만 저장할 수 있습니다.";
        return false;
    }

    // 투명도가 없는 그림이므로 다른 프로그램과 가장 잘 맞는 24비트로 저장한다.
    const int width = image.Width();
    const int height = image.Height();
    const core::ConstImageView view = image.View();
    Gdiplus::Bitmap source(width, height, width * static_cast<int>(sizeof(core::Pixel)), PixelFormat32bppRGB,
        reinterpret_cast<BYTE*>(const_cast<core::Pixel*>(view.pixels)));
    const std::unique_ptr<Gdiplus::Bitmap> output(source.Clone(0, 0, width, height, PixelFormat24bppRGB));
    if (output == nullptr || output->GetLastStatus() != Gdiplus::Ok)
    {
        error = L"메모리가 부족합니다.";
        return false;
    }
    output->SetResolution(96.0f, 96.0f);

    ULONG quality = 95;
    Gdiplus::EncoderParameters parameters{};
    parameters.Count = 1;
    parameters.Parameter[0].Guid = Gdiplus::EncoderQuality;
    parameters.Parameter[0].Type = Gdiplus::EncoderParameterValueTypeLong;
    parameters.Parameter[0].NumberOfValues = 1;
    parameters.Parameter[0].Value = &quality;
    const bool isJpeg = wcscmp(mimeType, L"image/jpeg") == 0;

    // 저장하다 실패해도 원래 파일이 남도록 임시 파일에 쓴 뒤 바꿔치기한다.
    const CString temporary = CreateTemporaryFileFor(path);
    if (temporary.IsEmpty() || output->Save(temporary, &encoder, isJpeg ? &parameters : nullptr) != Gdiplus::Ok
        || !::MoveFileEx(temporary, path, MOVEFILE_REPLACE_EXISTING | MOVEFILE_COPY_ALLOWED))
    {
        if (!temporary.IsEmpty())
        {
            ::DeleteFile(temporary);
        }
        error = L"파일을 쓸 수 없습니다. 쓰기 권한과 남은 디스크 공간을 확인해 주세요.";
        return false;
    }
    return true;
}

} // namespace ImageFile
