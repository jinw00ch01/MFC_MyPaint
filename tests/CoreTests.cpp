// core 폴더(순수 C++ 알고리즘)의 단위 테스트.
// 답을 아는 합성 이미지를 만들어 넣고, 결과가 그 답과 같은지 확인한다.
// 외부 테스트 도구를 쓰지 않고, 실패가 하나라도 있으면 0이 아닌 값으로 끝난다.

#include "../MyPaint/core/Inspector.h"
#include "../MyPaint/core/PixelOps.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <functional>
#include <numeric>
#include <random>
#include <string>
#include <vector>

using namespace core;

// ---------------------------------------------------------------- 테스트 도구

namespace
{

int g_checks = 0;
int g_failures = 0;

void Check(bool passed, const char* expression, int line)
{
    ++g_checks;
    if (!passed)
    {
        ++g_failures;
        std::printf("    FAILED line %d: %s\n", line, expression);
    }
}

#define CHECK(expression) Check((expression), #expression, __LINE__)

struct TestCase
{
    const char* name;
    std::function<void()> run;
};

std::vector<TestCase>& Tests()
{
    static std::vector<TestCase> tests;
    return tests;
}

struct Registrar
{
    Registrar(const char* name, std::function<void()> run) { Tests().push_back({ name, std::move(run) }); }
};

#define TEST(name)                                  \
    void name();                                    \
    const Registrar registrar_##name(#name, &name); \
    void name()

bool Near(double a, double b) { return std::fabs(a - b) < 1e-9; }

constexpr Pixel kWhite = MakePixel(255, 255, 255);
constexpr Pixel kBlack = MakePixel(0, 0, 0);
constexpr Pixel kRed = MakePixel(255, 0, 0);

// 픽셀 메모리를 소유하는 테스트용 이미지.
struct TestImage
{
    int width;
    int height;
    std::vector<Pixel> pixels;

    TestImage(int w, int h, Pixel color = kWhite) : width(w), height(h), pixels(static_cast<size_t>(w) * h, color) {}

    ImageView View() { return { pixels.data(), width, height }; }
    ConstImageView ConstView() const { return { pixels.data(), width, height }; }

    void FillRect(const Rect& r, Pixel color)
    {
        for (int y = r.y; y < r.y + r.height; ++y)
        {
            for (int x = r.x; x < r.x + r.width; ++x)
            {
                View().At(x, y) = color;
            }
        }
    }

    int CountOf(Pixel color) const { return static_cast<int>(std::count(pixels.begin(), pixels.end(), color)); }
};

// '#'은 1, 나머지는 0인 이진 이미지를 만든다.
ByteImage MaskFrom(const std::vector<std::string>& rows)
{
    ByteImage mask;
    mask.height = static_cast<int>(rows.size());
    mask.width = static_cast<int>(rows.front().size());
    for (const std::string& row : rows)
    {
        for (const char c : row)
        {
            mask.pixels.push_back(c == '#' ? std::uint8_t{ 1 } : std::uint8_t{ 0 });
        }
    }
    return mask;
}

bool SameBox(const Rect& a, const Rect& b)
{
    return a.x == b.x && a.y == b.y && a.width == b.width && a.height == b.height;
}

// ---------------------------------------------------------------- 회색조와 히스토그램

TEST(Gray_uses_bt601_weights)
{
    TestImage image(6, 1);
    image.pixels = { kBlack, kWhite, kRed, MakePixel(0, 255, 0), MakePixel(0, 0, 255), MakePixel(100, 100, 100) };
    const ByteImage gray = ToGray(image.ConstView(), { 0, 0, 6, 1 });
    const std::vector<std::uint8_t> expected{ 0, 255, 76, 150, 29, 100 };
    CHECK(gray.pixels == expected);
}

TEST(Gray_reads_only_the_roi)
{
    TestImage image(5, 4);
    image.View().At(2, 1) = kBlack;
    const ByteImage gray = ToGray(image.ConstView(), { 2, 1, 2, 2 });
    CHECK(gray.width == 2 && gray.height == 2);
    CHECK(gray.pixels == (std::vector<std::uint8_t>{ 0, 255, 255, 255 }));
}

TEST(Histogram_counts_every_pixel)
{
    const ByteImage gray{ 3, 2, { 0, 0, 7, 255, 255, 255 } };
    const Histogram histogram = BuildHistogram(gray);
    CHECK(histogram[0] == 2);
    CHECK(histogram[7] == 1);
    CHECK(histogram[255] == 3);
    CHECK(std::accumulate(histogram.begin(), histogram.end(), 0) == 6);
}

// ---------------------------------------------------------------- Otsu 임계값

TEST(Otsu_picks_the_middle_of_an_empty_valley)
{
    Histogram histogram{};
    histogram[0] = 100;
    histogram[255] = 100;
    CHECK(OtsuThreshold(histogram) == 127); // 0~254의 가운데

    histogram = {};
    histogram[50] = 100;
    histogram[200] = 30;
    CHECK(OtsuThreshold(histogram) == (50 + 199) / 2);
}

TEST(Otsu_reports_when_there_is_only_one_level)
{
    Histogram histogram{};
    histogram[180] = 1000;
    CHECK(OtsuThreshold(histogram) == -1);
    CHECK(OtsuThreshold(Histogram{}) == -1);
}

TEST(Otsu_ignores_splits_below_the_minimum_contrast)
{
    Histogram histogram{};
    histogram[100] = 500;
    histogram[140] = 500;
    CHECK(OtsuThreshold(histogram, 40) == (100 + 139) / 2); // 차이가 꼭 40이면 나눈다.
    CHECK(OtsuThreshold(histogram, 41) == -1);
}

// Otsu의 다른 정의(무리 안의 분산을 가장 작게)로 직접 구한 답과 비교한다.
TEST(Otsu_matches_the_within_class_definition)
{
    std::mt19937 random(12345);
    for (int round = 0; round < 50; ++round)
    {
        Histogram histogram{};
        std::normal_distribution<double> dark(60.0 + round, 12.0);
        std::normal_distribution<double> bright(170.0, 20.0);
        for (int i = 0; i < 2000; ++i)
        {
            ++histogram[std::clamp(static_cast<int>(dark(random)), 0, 255)];
            ++histogram[std::clamp(static_cast<int>(bright(random)), 0, 255)];
        }

        const auto withinVariance = [&](int threshold)
        {
            double sum = 0.0;
            for (int group = 0; group < 2; ++group)
            {
                const int first = group == 0 ? 0 : threshold + 1;
                const int last = group == 0 ? threshold : 255;
                double count = 0.0;
                double mean = 0.0;
                for (int v = first; v <= last; ++v)
                {
                    count += histogram[v];
                    mean += static_cast<double>(v) * histogram[v];
                }
                if (count == 0.0)
                {
                    return 1e300;
                }
                mean /= count;
                for (int v = first; v <= last; ++v)
                {
                    sum += histogram[v] * (v - mean) * (v - mean);
                }
            }
            return sum;
        };

        double best = 1e300;
        for (int t = 0; t < 255; ++t)
        {
            best = std::min(best, withinVariance(t));
        }
        const double chosen = withinVariance(OtsuThreshold(histogram));
        CHECK(std::fabs(chosen - best) <= best * 1e-9);
    }
}

// ---------------------------------------------------------------- 이진화

TEST(Binarize_puts_the_threshold_itself_on_the_dark_side)
{
    const ByteImage gray{ 4, 1, { 99, 100, 101, 255 } };
    CHECK(Binarize(gray, 100, DefectPolarity::Dark).pixels == (std::vector<std::uint8_t>{ 1, 1, 0, 0 }));
    CHECK(Binarize(gray, 100, DefectPolarity::Bright).pixels == (std::vector<std::uint8_t>{ 0, 0, 1, 1 }));
}

// ---------------------------------------------------------------- 연결 요소 라벨링

TEST(Blobs_none_in_an_empty_mask)
{
    CHECK(FindBlobs(MaskFrom({ "....", "...." })).empty());
}

TEST(Blobs_measure_a_rectangle)
{
    const auto blobs = FindBlobs(MaskFrom({
        ".......",
        "..####.",
        "..####.",
        "..####.",
    }));
    CHECK(blobs.size() == 1);
    CHECK(blobs[0].area == 12);
    CHECK(SameBox(blobs[0].box, { 2, 1, 4, 3 }));
    CHECK(Near(blobs[0].centerX, 3.5));
    CHECK(Near(blobs[0].centerY, 2.0));
}

TEST(Blobs_join_diagonally)
{
    const auto blobs = FindBlobs(MaskFrom({
        "#...#",
        ".#.#.",
        "..#..",
    }));
    CHECK(blobs.size() == 1);
    CHECK(blobs[0].area == 5);
}

TEST(Blobs_merge_arms_that_meet_later)
{
    // 위에서 훑을 때는 갈래마다 다른 라벨을 받지만 아래에서 만나 하나가 된다.
    const auto blobs = FindBlobs(MaskFrom({
        "#.#.#.#",
        "#.#.#.#",
        "#######",
    }));
    CHECK(blobs.size() == 1);
    CHECK(blobs[0].area == 15);
    CHECK(SameBox(blobs[0].box, { 0, 0, 7, 3 }));
}

TEST(Blobs_keep_a_ring_and_its_inner_dot_apart)
{
    const auto blobs = FindBlobs(MaskFrom({
        "#######",
        "#.....#",
        "#..#..#",
        "#.....#",
        "#######",
    }));
    CHECK(blobs.size() == 2);
    CHECK(blobs[0].area == 20);
    CHECK(blobs[1].area == 1);
    CHECK(Near(blobs[1].centerX, 3.0) && Near(blobs[1].centerY, 2.0));
}

TEST(Blobs_are_numbered_from_top_to_bottom)
{
    const auto blobs = FindBlobs(MaskFrom({
        ".....#",
        "##....",
        "......",
        "...###",
    }));
    CHECK(blobs.size() == 3);
    CHECK(blobs[0].area == 1 && blobs[1].area == 2 && blobs[2].area == 3);
}

// 무작위 그림에서 훨씬 단순한 방법(퍼뜨리기)으로 센 결과와 비교한다.
TEST(Blobs_match_a_simple_reference_on_random_masks)
{
    std::mt19937 random(2026);
    for (int round = 0; round < 200; ++round)
    {
        const int width = 1 + static_cast<int>(random() % 40);
        const int height = 1 + static_cast<int>(random() % 40);
        const unsigned density = 10 + random() % 80;
        ByteImage mask{ width, height, {} };
        for (int i = 0; i < width * height; ++i)
        {
            mask.pixels.push_back(random() % 100 < density ? std::uint8_t{ 1 } : std::uint8_t{ 0 });
        }

        std::vector<int> expectedAreas;
        std::vector<std::uint8_t> left = mask.pixels;
        for (int start = 0; start < width * height; ++start)
        {
            if (left[start] == 0)
            {
                continue;
            }
            int area = 0;
            std::vector<int> stack{ start };
            left[start] = 0;
            while (!stack.empty())
            {
                const int index = stack.back();
                stack.pop_back();
                ++area;
                const int x = index % width;
                const int y = index / width;
                for (int ny = std::max(0, y - 1); ny <= std::min(height - 1, y + 1); ++ny)
                {
                    for (int nx = std::max(0, x - 1); nx <= std::min(width - 1, x + 1); ++nx)
                    {
                        if (left[ny * width + nx] != 0)
                        {
                            left[ny * width + nx] = 0;
                            stack.push_back(ny * width + nx);
                        }
                    }
                }
            }
            expectedAreas.push_back(area);
        }

        std::vector<int> actualAreas;
        for (const Blob& blob : FindBlobs(mask))
        {
            actualAreas.push_back(blob.area);
        }
        CHECK(actualAreas == expectedAreas); // 두 방법 모두 첫 픽셀을 만난 순서로 늘어놓는다.
    }
}

TEST(Area_filter_includes_both_limits)
{
    std::vector<Blob> blobs(4);
    blobs[0].area = 9;
    blobs[1].area = 10;
    blobs[2].area = 50;
    blobs[3].area = 51;
    const auto limited = FilterByArea(blobs, 10, 50);
    CHECK(limited.size() == 2);
    CHECK(limited[0].area == 10 && limited[1].area == 50);
    CHECK(FilterByArea(blobs, 10, 0).size() == 3); // 0이면 위쪽 제한 없음
}

// ---------------------------------------------------------------- 전체 검사

// 회색 판(200) 위에 어두운 결함 5개와 작은 잡음 3개가 있는 그림.
TestImage MakePlateWithFiveDefects()
{
    const Pixel plate = MakePixel(200, 200, 200);
    const Pixel dark = MakePixel(40, 40, 40);
    TestImage image(320, 240, plate);
    image.FillRect({ 20, 20, 30, 10 }, dark);   // 300
    image.FillRect({ 100, 40, 5, 40 }, dark);   // 200
    image.FillRect({ 200, 60, 20, 20 }, dark);  // 400
    image.FillRect({ 50, 150, 10, 10 }, dark);  // 100
    image.FillRect({ 250, 200, 25, 20 }, dark); // 500
    image.FillRect({ 10, 100, 2, 2 }, dark);    // 잡음
    image.FillRect({ 160, 120, 1, 1 }, dark);
    image.FillRect({ 300, 10, 3, 3 }, dark);
    return image;
}

TEST(Inspect_finds_the_known_defects)
{
    const TestImage image = MakePlateWithFiveDefects();
    InspectionParams params;
    params.minArea = 20;
    const InspectionResult result = Inspect(image.ConstView(), { 0, 0, 320, 240 }, params);

    CHECK(result.candidateCount == 8);
    CHECK(result.defects.size() == 5);
    CHECK(result.totalArea == 1500);
    CHECK(result.threshold == (40 + 199) / 2);
    CHECK(!result.isOk);

    const std::vector<int> areas{ 300, 200, 400, 100, 500 };
    const std::vector<Rect> boxes{
        { 20, 20, 30, 10 }, { 100, 40, 5, 40 }, { 200, 60, 20, 20 }, { 50, 150, 10, 10 }, { 250, 200, 25, 20 }
    };
    for (size_t i = 0; i < result.defects.size(); ++i)
    {
        const Blob& defect = result.defects[i];
        CHECK(defect.area == areas[i]);
        CHECK(SameBox(defect.box, boxes[i]));
        CHECK(Near(defect.centerX, boxes[i].x + (boxes[i].width - 1) / 2.0));
        CHECK(Near(defect.centerY, boxes[i].y + (boxes[i].height - 1) / 2.0));
    }
}

TEST(Inspect_finds_bright_defects_too)
{
    TestImage image(100, 80, MakePixel(60, 60, 60));
    image.FillRect({ 10, 10, 8, 8 }, MakePixel(230, 230, 230));
    InspectionParams params;
    params.polarity = DefectPolarity::Bright;
    const InspectionResult bright = Inspect(image.ConstView(), { 0, 0, 100, 80 }, params);
    CHECK(bright.defects.size() == 1);
    CHECK(bright.totalArea == 64);
}

TEST(Inspect_only_looks_inside_the_roi)
{
    const TestImage image = MakePlateWithFiveDefects();
    InspectionParams params;
    // 결함 3번(200,60 20x20)의 왼쪽 절반만 걸치는 영역
    const InspectionResult result = Inspect(image.ConstView(), { 150, 50, 60, 60 }, params);
    CHECK(result.defects.size() == 1);
    CHECK(result.defects[0].area == 10 * 20);
    CHECK(SameBox(result.defects[0].box, { 200, 60, 10, 20 })); // 좌표는 그림 기준
    CHECK(result.mask.width == 60 && result.mask.height == 60);
}

TEST(Inspect_clips_the_roi_to_the_image)
{
    const TestImage image = MakePlateWithFiveDefects();
    const InspectionResult result = Inspect(image.ConstView(), { -50, -50, 1000, 1000 }, InspectionParams{});
    CHECK(SameBox(result.roi, { 0, 0, 320, 240 }));
    CHECK(result.defects.size() == 5);

    const InspectionResult outside = Inspect(image.ConstView(), { 500, 500, 10, 10 }, InspectionParams{});
    CHECK(outside.roi.IsEmpty());
    CHECK(outside.defects.empty());
    CHECK(!outside.IsInspected() && !outside.isOk); // 검사하지 않은 것을 합격으로 판정하지 않는다.
    CHECK(ToCsv(InspectionParams{}, outside).find("판정,검사 안 함\r\n") != std::string::npos);
}

TEST(Inspect_reports_no_defect_on_a_flat_image)
{
    for (const int level : { 0, 90, 255 })
    {
        const TestImage image(64, 64, MakePixel(level, level, level));
        const InspectionResult result = Inspect(image.ConstView(), { 0, 0, 64, 64 }, InspectionParams{});
        CHECK(!result.hasContrast);
        CHECK(result.defects.empty());
        CHECK(result.isOk);
    }
}

// 밝기가 level에서 noise만큼 흔들리는 판. 실제 카메라 영상처럼 배경에 잡음이 있다.
TestImage MakeNoisyPlate(int level, int noise)
{
    TestImage image(320, 240);
    std::mt19937 random(1223);
    std::uniform_int_distribution<int> value(level - noise, level + noise);
    for (Pixel& pixel : image.pixels)
    {
        const int gray = value(random);
        pixel = MakePixel(gray, gray, gray);
    }
    return image;
}

// 결함이 없는 판을 NG로 판정하지 않아야 한다. 보통의 Otsu는 배경 잡음을 반으로 가른다.
TEST(Inspect_passes_a_clean_noisy_plate)
{
    const TestImage image = MakeNoisyPlate(200, 8);
    const Rect all{ 0, 0, 320, 240 };
    const int plainOtsu = OtsuThreshold(BuildHistogram(ToGray(image.ConstView(), all)));
    CHECK(plainOtsu > 192 && plainOtsu < 208);

    for (const DefectPolarity polarity : { DefectPolarity::Dark, DefectPolarity::Bright })
    {
        InspectionParams params;
        params.polarity = polarity;
        const InspectionResult result = Inspect(image.ConstView(), all, params);
        CHECK(!result.hasContrast);
        CHECK(result.defects.empty());
        CHECK(result.isOk);
    }
}

// 결함이 아주 작아도 배경 잡음이 아니라 결함을 가르는 임계값을 골라야 한다.
TEST(Inspect_finds_one_tiny_defect_on_a_noisy_plate)
{
    TestImage image = MakeNoisyPlate(200, 8);
    image.FillRect({ 100, 50, 6, 5 }, MakePixel(60, 60, 60));
    const InspectionResult result = Inspect(image.ConstView(), { 0, 0, 320, 240 }, InspectionParams{});
    CHECK(result.threshold == (60 + 191) / 2);
    CHECK(result.candidateCount == 1);
    CHECK(result.defects.size() == 1);
    CHECK(result.totalArea == 30);
    CHECK(!result.defects.empty() && SameBox(result.defects[0].box, { 100, 50, 6, 5 }));
}

TEST(Inspect_uses_the_manual_threshold)
{
    TestImage image(50, 50, MakePixel(200, 200, 200));
    image.FillRect({ 5, 5, 10, 10 }, MakePixel(150, 150, 150));
    image.FillRect({ 30, 30, 10, 10 }, MakePixel(50, 50, 50));
    InspectionParams params;
    params.autoThreshold = false;
    params.threshold = 100;
    CHECK(Inspect(image.ConstView(), { 0, 0, 50, 50 }, params).defects.size() == 1);
    params.threshold = 150;
    CHECK(Inspect(image.ConstView(), { 0, 0, 50, 50 }, params).defects.size() == 2);
}

TEST(Judge_accepts_values_equal_to_the_limits)
{
    const TestImage image = MakePlateWithFiveDefects(); // 5개, 합계 1500
    const auto isOk = [&](int count, int area)
    {
        InspectionParams params;
        params.allowedCount = count;
        params.allowedArea = area;
        return Inspect(image.ConstView(), { 0, 0, 320, 240 }, params).isOk;
    };
    CHECK(isOk(5, 1500));
    CHECK(!isOk(4, 1500));
    CHECK(!isOk(5, 1499));
}

TEST(Inspect_never_changes_the_image)
{
    const TestImage image = MakePlateWithFiveDefects();
    const std::vector<Pixel> before = image.pixels;
    Inspect(image.ConstView(), { 0, 0, 320, 240 }, InspectionParams{});
    CHECK(image.pixels == before);
}

TEST(Csv_lists_the_verdict_and_every_defect)
{
    const TestImage image = MakePlateWithFiveDefects();
    const InspectionParams params;
    const std::string csv = ToCsv(params, Inspect(image.ConstView(), { 0, 0, 320, 240 }, params));
    CHECK(csv.find("판정,NG\r\n") != std::string::npos);
    CHECK(csv.find("결함 개수,5\r\n") != std::string::npos);
    CHECK(csv.find("결함 면적 합계(px),1500\r\n") != std::string::npos);
    CHECK(csv.find("최대 면적(px),제한 없음\r\n") != std::string::npos);
    CHECK(csv.find("\r\n1,34.50,24.50,20,20,30,10,300\r\n") != std::string::npos);
    CHECK(csv.find("\r\n5,262.00,209.50,250,200,25,20,500\r\n") != std::string::npos);

    const TestImage flat(10, 10);
    const std::string clean = ToCsv(params, Inspect(flat.ConstView(), { 0, 0, 10, 10 }, params));
    CHECK(clean.find("판정,OK\r\n") != std::string::npos);
    CHECK(clean.find("임계값,없음(밝기 차이가 작음)\r\n") != std::string::npos);
}

// ---------------------------------------------------------------- 채우기

TEST(Fill_stays_inside_a_closed_outline)
{
    TestImage image(20, 20);
    image.FillRect({ 5, 5, 10, 10 }, kBlack);
    image.FillRect({ 6, 6, 8, 8 }, kWhite); // 두께 1픽셀 테두리
    const Rect changed = FloodFill(image.View(), 10, 10, kRed);
    CHECK(image.CountOf(kRed) == 64);
    CHECK(image.CountOf(kBlack) == 36);
    CHECK(SameBox(changed, { 6, 6, 8, 8 }));
}

TEST(Fill_does_not_leak_through_a_diagonal_gap)
{
    TestImage image(3, 3);
    image.View().At(1, 0) = kBlack;
    image.View().At(0, 1) = kBlack;
    FloodFill(image.View(), 0, 0, kRed);
    CHECK(image.CountOf(kRed) == 1);
}

TEST(Fill_ignores_the_unused_byte)
{
    TestImage image(4, 4);
    image.View().At(2, 2) |= 0xFF000000; // GDI+가 남길 수 있는 값
    FloodFill(image.View(), 0, 0, kRed);
    CHECK(image.CountOf(kRed) == 16);
}

TEST(Fill_does_nothing_for_the_same_color_or_outside)
{
    TestImage image(4, 4);
    CHECK(FloodFill(image.View(), 1, 1, kWhite).IsEmpty());
    CHECK(FloodFill(image.View(), -1, 0, kRed).IsEmpty());
    CHECK(FloodFill(image.View(), 4, 0, kRed).IsEmpty());
    CHECK(image.CountOf(kWhite) == 16);
}

TEST(Fill_handles_a_large_image)
{
    TestImage image(3000, 2000);
    FloodFill(image.View(), 1500, 1000, kRed);
    CHECK(image.CountOf(kRed) == 3000 * 2000);
}

// ---------------------------------------------------------------- 붓

TEST(Stamp_draws_both_end_points)
{
    TestImage image(10, 10);
    StampLine(image.View(), 1, 2, 7, 5, 1, BrushTip::Round, kBlack);
    CHECK(image.View().At(1, 2) == kBlack);
    CHECK(image.View().At(7, 5) == kBlack);
    CHECK(image.CountOf(kBlack) == 7); // 가로로 7칸을 지나는 1픽셀 선
}

TEST(Stamp_sizes_are_exact)
{
    for (int size = 1; size <= 30; ++size)
    {
        for (const BrushTip tip : { BrushTip::Round, BrushTip::Square })
        {
            TestImage image(64, 64);
            StampLine(image.View(), 32, 32, 32, 32, size, tip, kBlack);
            int minX = 64;
            int maxX = -1;
            int minY = 64;
            int maxY = -1;
            for (int y = 0; y < 64; ++y)
            {
                for (int x = 0; x < 64; ++x)
                {
                    if (image.View().At(x, y) == kBlack)
                    {
                        minX = std::min(minX, x);
                        maxX = std::max(maxX, x);
                        minY = std::min(minY, y);
                        maxY = std::max(maxY, y);
                    }
                }
            }
            CHECK(maxX - minX + 1 == size);
            CHECK(maxY - minY + 1 == size);
            if (tip == BrushTip::Square)
            {
                CHECK(image.CountOf(kBlack) == size * size);
            }
        }
    }
}

TEST(Stamp_is_clipped_at_the_edges)
{
    TestImage image(10, 10);
    StampLine(image.View(), -20, -20, 30, 30, 5, BrushTip::Square, kBlack);
    CHECK(image.View().At(0, 0) == kBlack);
    CHECK(image.View().At(9, 9) == kBlack);
    CHECK(image.View().At(9, 0) == kWhite);
}

// ---------------------------------------------------------------- 회전과 대칭

TestImage Transformed(const TestImage& source, Transform transform)
{
    TestImage target = SwapsSides(transform) ? TestImage(source.height, source.width)
                                             : TestImage(source.width, source.height);
    ApplyTransform(source.ConstView(), target.View(), transform);
    return target;
}

TEST(Transform_moves_pixels_to_the_right_place)
{
    TestImage image(3, 2);
    image.pixels = {
        1, 2, 3,
        4, 5, 6,
    };
    CHECK(Transformed(image, Transform::RotateRight).pixels == (std::vector<Pixel>{ 4, 1, 5, 2, 6, 3 }));
    CHECK(Transformed(image, Transform::RotateLeft).pixels == (std::vector<Pixel>{ 3, 6, 2, 5, 1, 4 }));
    CHECK(Transformed(image, Transform::Rotate180).pixels == (std::vector<Pixel>{ 6, 5, 4, 3, 2, 1 }));
    CHECK(Transformed(image, Transform::FlipHorizontal).pixels == (std::vector<Pixel>{ 3, 2, 1, 6, 5, 4 }));
    CHECK(Transformed(image, Transform::FlipVertical).pixels == (std::vector<Pixel>{ 4, 5, 6, 1, 2, 3 }));
}

TEST(Transform_rotating_four_times_restores_the_image)
{
    TestImage image(7, 4);
    std::iota(image.pixels.begin(), image.pixels.end(), 1u);
    TestImage turned = image;
    for (int i = 0; i < 4; ++i)
    {
        turned = Transformed(turned, Transform::RotateRight);
    }
    CHECK(turned.width == image.width && turned.pixels == image.pixels);
}

} // namespace

int main()
{
    int failedTests = 0;
    for (const TestCase& test : Tests())
    {
        const int before = g_failures;
        test.run();
        const bool passed = g_failures == before;
        failedTests += passed ? 0 : 1;
        std::printf("[%s] %s\n", passed ? " OK " : "FAIL", test.name);
    }
    std::printf("\n%zu tests, %d checks, %d failed tests\n", Tests().size(), g_checks, failedTests);
    return failedTests == 0 ? 0 : 1;
}
