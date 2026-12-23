#pragma once

// 비전 검사 알고리즘.
// 처리 순서: 회색조 변환 -> 임계값 이진화 -> 연결 요소 라벨링 -> 면적 필터 -> OK/NG 판정

#include "ImageView.h"

#include <array>
#include <cstdint>
#include <string>
#include <vector>

namespace core
{

// 찾으려는 결함이 배경보다 어두운지, 밝은지.
enum class DefectPolarity
{
    Dark,
    Bright,
};

struct InspectionParams
{
    DefectPolarity polarity = DefectPolarity::Dark;
    bool autoThreshold = true; // true면 Otsu 방법으로 임계값을 정한다.
    int minContrast = 40;      // 자동일 때, 결함과 배경의 평균 밝기 차이가 이보다 작으면 결함으로 보지 않는다.
    int threshold = 128;       // 어두운 결함은 이 값 이하, 밝은 결함은 이 값 초과.
    int minArea = 20;          // 이보다 작은 덩어리는 잡음으로 보고 버린다(픽셀 수).
    int maxArea = 0;           // 이보다 큰 덩어리는 버린다. 0이면 제한하지 않는다.
    int allowedCount = 0;      // 결함 개수가 이 값을 넘으면 NG.
    int allowedArea = 1000;    // 결함 면적의 합이 이 값을 넘으면 NG.
};

// 픽셀마다 1바이트인 이미지. 회색조(0~255)와 이진 이미지(0 또는 1)에 함께 쓴다.
struct ByteImage
{
    int width = 0;
    int height = 0;
    std::vector<std::uint8_t> pixels;
};

using Histogram = std::array<int, 256>;

// 서로 이어진 픽셀 덩어리 하나.
struct Blob
{
    Rect box;             // 경계 상자
    double centerX = 0.0; // 무게 중심(픽셀 좌표의 평균)
    double centerY = 0.0;
    int area = 0;         // 픽셀 수
};

struct InspectionResult
{
    Rect roi;                  // 실제로 검사한 영역(그림 좌표)
    Histogram histogram{};     // 검사 영역의 밝기 분포
    int threshold = 0;         // 실제로 적용한 임계값
    bool hasContrast = true;   // false면 밝기 차이가 작아 임계값을 정하지 않았다(자동일 때만).
    ByteImage mask;            // 이진화 결과. 크기는 roi와 같고 1이 결함 후보다.
    int candidateCount = 0;    // 면적 필터를 적용하기 전의 덩어리 수
    std::vector<Blob> defects; // 면적 필터를 통과한 결함(그림 좌표). 결함 번호는 순서 + 1이다.
    long long totalArea = 0;   // 결함 면적의 합
    bool isOk = true;          // 판정. 검사하지 않았으면 false

    // 검사 영역이 그림과 겹치지 않으면 검사하지 않는다. 이때는 OK도 NG도 아니다.
    bool IsInspected() const { return !roi.IsEmpty(); }
};

// ---- 단계별 함수 ----

// 그림에서 roi 부분만 회색조로 바꾼다. roi는 그림 안에 있어야 한다.
ByteImage ToGray(const ConstImageView& image, const Rect& roi);

Histogram BuildHistogram(const ByteImage& gray);

// 두 무리로 나눴을 때 무리 사이의 분산이 가장 커지는 밝기를 찾는다(Otsu 방법).
// 결함이 없거나 아주 작으면 이 방법은 배경 잡음을 반으로 가른다. 그래서 두 무리의 평균 밝기 차이가
// minContrast보다 작은 후보는 제외하고, 남는 후보가 없으면 -1을 돌려준다.
int OtsuThreshold(const Histogram& histogram, int minContrast = 0);

ByteImage Binarize(const ByteImage& gray, int threshold, DefectPolarity polarity);

// 8방향으로 이어진 1 픽셀을 묶는다. 위에서 아래, 왼쪽에서 오른쪽으로 먼저 만난 순서로 돌려준다.
std::vector<Blob> FindBlobs(const ByteImage& mask);

std::vector<Blob> FilterByArea(const std::vector<Blob>& blobs, int minArea, int maxArea);

// ---- 전체 과정 ----

// roi가 그림 밖으로 나가면 겹치는 부분만 검사한다. 원본 그림은 읽기만 한다.
InspectionResult Inspect(const ConstImageView& image, const Rect& roi, const InspectionParams& params);

// 판정, 검사 조건, 결함 목록을 CSV 문자열(UTF-8)로 만든다.
std::string ToCsv(const InspectionParams& params, const InspectionResult& result);

} // namespace core
