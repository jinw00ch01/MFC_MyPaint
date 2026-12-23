#include "Inspector.h"

#include <algorithm>
#include <iomanip>
#include <iterator>
#include <locale>
#include <sstream>

namespace core
{

ByteImage ToGray(const ConstImageView& image, const Rect& roi)
{
    ByteImage gray;
    gray.width = roi.width;
    gray.height = roi.height;
    gray.pixels.resize(static_cast<std::size_t>(roi.width) * roi.height);

    std::uint8_t* out = gray.pixels.data();
    for (int y = 0; y < roi.height; ++y)
    {
        const Pixel* row = image.Row(roi.y + y) + roi.x;
        for (int x = 0; x < roi.width; ++x)
        {
            // ITU-R BT.601 가중치. 정수 연산으로 반올림한다.
            const Pixel pixel = row[x];
            const int luma = 299 * RedOf(pixel) + 587 * GreenOf(pixel) + 114 * BlueOf(pixel);
            *out++ = static_cast<std::uint8_t>((luma + 500) / 1000);
        }
    }
    return gray;
}

Histogram BuildHistogram(const ByteImage& gray)
{
    Histogram histogram{};
    for (const std::uint8_t value : gray.pixels)
    {
        ++histogram[value];
    }
    return histogram;
}

int OtsuThreshold(const Histogram& histogram, int minContrast)
{
    long long totalCount = 0;
    double totalSum = 0.0;
    for (int value = 0; value < 256; ++value)
    {
        totalCount += histogram[value];
        totalSum += static_cast<double>(value) * histogram[value];
    }

    long long darkCount = 0; // 밝기가 threshold 이하인 무리
    double darkSum = 0.0;
    double bestVariance = 0.0;
    int firstBest = -1;
    int lastBest = -1;

    for (int threshold = 0; threshold < 255; ++threshold)
    {
        darkCount += histogram[threshold];
        darkSum += static_cast<double>(threshold) * histogram[threshold];
        const long long brightCount = totalCount - darkCount;
        if (darkCount == 0 || brightCount == 0)
        {
            continue;
        }

        const double darkMean = darkSum / static_cast<double>(darkCount);
        const double brightMean = (totalSum - darkSum) / static_cast<double>(brightCount);
        const double difference = brightMean - darkMean;
        if (difference < minContrast)
        {
            continue;
        }
        const double variance =
            static_cast<double>(darkCount) * static_cast<double>(brightCount) * difference * difference;

        if (variance > bestVariance)
        {
            bestVariance = variance;
            firstBest = threshold;
            lastBest = threshold;
        }
        else if (firstBest >= 0 && variance == bestVariance && lastBest == threshold - 1)
        {
            // 두 봉우리 사이에 빈 구간이 있으면 같은 값이 이어진다.
            lastBest = threshold;
        }
    }

    // 이어진 구간의 가운데를 고르면 두 봉우리에서 똑같이 떨어져 잡음에 덜 흔들린다.
    return firstBest < 0 ? -1 : (firstBest + lastBest) / 2;
}

ByteImage Binarize(const ByteImage& gray, int threshold, DefectPolarity polarity)
{
    ByteImage mask;
    mask.width = gray.width;
    mask.height = gray.height;
    mask.pixels.resize(gray.pixels.size());

    const bool wantDark = polarity == DefectPolarity::Dark;
    std::transform(gray.pixels.begin(), gray.pixels.end(), mask.pixels.begin(),
        [=](std::uint8_t value)
        {
            const bool isDark = value <= threshold;
            return static_cast<std::uint8_t>(isDark == wantDark ? 1 : 0);
        });
    return mask;
}

namespace
{

// 같은 덩어리로 밝혀진 라벨을 하나로 묶는 자료 구조(union-find).
class LabelSets
{
public:
    LabelSets() : m_parent{ 0 } {} // 0번은 배경

    int Add()
    {
        const int label = static_cast<int>(m_parent.size());
        m_parent.push_back(label);
        return label;
    }

    int Find(int label)
    {
        while (m_parent[label] != label)
        {
            m_parent[label] = m_parent[m_parent[label]]; // 경로 압축
            label = m_parent[label];
        }
        return label;
    }

    // 두 묶음을 합치고 대표 라벨을 돌려준다.
    int Merge(int a, int b)
    {
        const int rootA = Find(a);
        const int rootB = Find(b);
        const int root = std::min(rootA, rootB);
        m_parent[rootA] = root;
        m_parent[rootB] = root;
        return root;
    }

    int Count() const { return static_cast<int>(m_parent.size()); }

private:
    std::vector<int> m_parent;
};

} // namespace

std::vector<Blob> FindBlobs(const ByteImage& mask)
{
    const int width = mask.width;
    const int height = mask.height;
    std::vector<int> labels(mask.pixels.size(), 0);
    LabelSets sets;

    // 첫 번째 훑기: 이미 지나온 이웃(왼쪽, 왼쪽 위, 위, 오른쪽 위)의 라벨을 물려받는다.
    // 서로 다른 라벨이 만나면 같은 덩어리라고 기록해 둔다.
    for (int y = 0; y < height; ++y)
    {
        const std::size_t rowStart = static_cast<std::size_t>(y) * width;
        for (int x = 0; x < width; ++x)
        {
            const std::size_t index = rowStart + x;
            if (mask.pixels[index] == 0)
            {
                continue;
            }

            int label = 0;
            const auto inherit = [&](std::size_t neighbor)
            {
                const int other = labels[neighbor];
                if (other != 0)
                {
                    label = label == 0 ? other : sets.Merge(label, other);
                }
            };

            if (x > 0)
            {
                inherit(index - 1);
            }
            if (y > 0)
            {
                const std::size_t above = index - width;
                if (x > 0)
                {
                    inherit(above - 1);
                }
                inherit(above);
                if (x + 1 < width)
                {
                    inherit(above + 1);
                }
            }
            labels[index] = label != 0 ? label : sets.Add();
        }
    }

    // 두 번째 훑기: 대표 라벨별로 면적, 경계 상자, 좌표 합을 모은다.
    struct Stats
    {
        int area = 0;
        int minX = 0;
        int minY = 0;
        int maxX = 0;
        int maxY = 0;
        double sumX = 0.0;
        double sumY = 0.0;
    };
    std::vector<Stats> stats;
    std::vector<int> statsIndex(sets.Count(), -1); // 대표 라벨 -> stats 위치

    for (int y = 0; y < height; ++y)
    {
        const std::size_t rowStart = static_cast<std::size_t>(y) * width;
        for (int x = 0; x < width; ++x)
        {
            const int label = labels[rowStart + x];
            if (label == 0)
            {
                continue;
            }

            int& position = statsIndex[sets.Find(label)];
            if (position < 0)
            {
                position = static_cast<int>(stats.size());
                Stats first;
                first.minX = first.maxX = x;
                first.minY = first.maxY = y;
                stats.push_back(first);
            }

            Stats& s = stats[position];
            ++s.area;
            s.minX = std::min(s.minX, x);
            s.maxX = std::max(s.maxX, x);
            s.maxY = y; // 위에서 아래로 훑으므로 마지막에 만난 행이 가장 아래다.
            s.sumX += x;
            s.sumY += y;
        }
    }

    std::vector<Blob> blobs;
    blobs.reserve(stats.size());
    for (const Stats& s : stats)
    {
        Blob blob;
        blob.box = { s.minX, s.minY, s.maxX - s.minX + 1, s.maxY - s.minY + 1 };
        blob.centerX = s.sumX / s.area;
        blob.centerY = s.sumY / s.area;
        blob.area = s.area;
        blobs.push_back(blob);
    }
    return blobs;
}

std::vector<Blob> FilterByArea(const std::vector<Blob>& blobs, int minArea, int maxArea)
{
    std::vector<Blob> passed;
    std::copy_if(blobs.begin(), blobs.end(), std::back_inserter(passed),
        [=](const Blob& blob)
        {
            return blob.area >= minArea && (maxArea <= 0 || blob.area <= maxArea);
        });
    return passed;
}

InspectionResult Inspect(const ConstImageView& image, const Rect& roi, const InspectionParams& params)
{
    InspectionResult result;

    // 검사 영역을 그림 안으로 제한한다.
    const int left = std::clamp(roi.x, 0, image.width);
    const int top = std::clamp(roi.y, 0, image.height);
    const int right = std::clamp(roi.x + roi.width, left, image.width);
    const int bottom = std::clamp(roi.y + roi.height, top, image.height);
    result.roi = { left, top, right - left, bottom - top };
    result.threshold = params.threshold;
    if (result.roi.IsEmpty())
    {
        result.isOk = false; // 검사한 픽셀이 없으므로 합격이라고 할 수 없다.
        return result;
    }

    const ByteImage gray = ToGray(image, result.roi);
    result.histogram = BuildHistogram(gray);

    if (params.autoThreshold)
    {
        const int otsu = OtsuThreshold(result.histogram, params.minContrast);
        if (otsu < 0)
        {
            // 배경과 뚜렷이 다른 부분이 없으므로 결함도 없다.
            result.hasContrast = false;
            result.mask = { gray.width, gray.height, std::vector<std::uint8_t>(gray.pixels.size(), 0) };
            return result;
        }
        result.threshold = otsu;
    }

    result.mask = Binarize(gray, result.threshold, params.polarity);
    const std::vector<Blob> blobs = FindBlobs(result.mask);
    result.candidateCount = static_cast<int>(blobs.size());
    result.defects = FilterByArea(blobs, params.minArea, params.maxArea);

    for (Blob& defect : result.defects)
    {
        // 검사 영역 기준 좌표를 그림 기준 좌표로 옮긴다.
        defect.box.x += left;
        defect.box.y += top;
        defect.centerX += left;
        defect.centerY += top;
        result.totalArea += defect.area;
    }

    result.isOk = static_cast<int>(result.defects.size()) <= params.allowedCount
        && result.totalArea <= params.allowedArea;
    return result;
}

std::string ToCsv(const InspectionParams& params, const InspectionResult& result)
{
    std::ostringstream csv;
    csv.imbue(std::locale::classic()); // 소수점과 자릿수 구분이 PC 설정에 따라 바뀌지 않게 한다.
    csv << std::fixed << std::setprecision(2);

    const char* polarity = params.polarity == DefectPolarity::Dark ? "어두운 결함" : "밝은 결함";
    const char* method = params.autoThreshold ? "Otsu 자동" : "수동";

    csv << "항목,값\r\n";
    csv << "판정," << (!result.IsInspected() ? "검사 안 함" : result.isOk ? "OK" : "NG") << "\r\n";
    csv << "결함 개수," << result.defects.size() << "\r\n";
    csv << "결함 면적 합계(px)," << result.totalArea << "\r\n";
    csv << "허용 개수," << params.allowedCount << "\r\n";
    csv << "허용 면적 합계(px)," << params.allowedArea << "\r\n";
    csv << "결함 종류," << polarity << "\r\n";
    csv << "임계값 방식," << method << "\r\n";
    if (params.autoThreshold)
    {
        csv << "최소 밝기 차," << params.minContrast << "\r\n";
    }
    csv << "임계값,";
    if (result.hasContrast)
    {
        csv << result.threshold << "\r\n";
    }
    else
    {
        csv << "없음(밝기 차이가 작음)\r\n";
    }
    csv << "최소 면적(px)," << params.minArea << "\r\n";
    csv << "최대 면적(px),";
    if (params.maxArea > 0)
    {
        csv << params.maxArea << "\r\n";
    }
    else
    {
        csv << "제한 없음\r\n";
    }
    csv << "검사 영역 X," << result.roi.x << "\r\n";
    csv << "검사 영역 Y," << result.roi.y << "\r\n";
    csv << "검사 영역 너비," << result.roi.width << "\r\n";
    csv << "검사 영역 높이," << result.roi.height << "\r\n";
    csv << "\r\n";

    csv << "번호,중심 X,중심 Y,왼쪽,위,너비,높이,면적(px)\r\n";
    int number = 1;
    for (const Blob& defect : result.defects)
    {
        csv << number++ << ',' << defect.centerX << ',' << defect.centerY << ','
            << defect.box.x << ',' << defect.box.y << ',' << defect.box.width << ',' << defect.box.height << ','
            << defect.area << "\r\n";
    }
    return csv.str();
}

} // namespace core
