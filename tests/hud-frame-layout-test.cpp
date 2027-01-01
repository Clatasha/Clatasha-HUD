#include "../src/hud-frame-layout.hpp"

#ifdef NDEBUG
#undef NDEBUG
#endif
#include <cassert>

using namespace ClatashaHudFrame;

static_assert(ScaledHudDimension(kHudWidth, 100) == 145);
static_assert(ScaledHudDimension(kHudFrameHeight, 100) == 80);
static_assert(ScaledHudDimension(kHudWidth, 200) == 290);
static_assert(ScaledHudDimension(kHudHeight, 200) == 104);
static_assert(ScaledHudDimension(kHudWidth, 300) == 435);
static_assert(ScaledHudDimension(kHudFrameHeight, 300) == 240);
static_assert(ClampHudScale(-1) == 75);
static_assert(ClampHudScale(500) == 300);
static_assert(FitHudFrame(435, 240, 3840, 2160).width == 435);
static_assert(FitHudFrame(435, 240, 200, 100).height == 100);
static_assert(!ValidHudFrameSize(435, 240, 4));
static_assert(!ValidHudFrameSize(436, 240, 1744));

int main()
{
    for (int scale = kHudMinScale; scale <= kHudMaxScale; ++scale) {
        const int width = ScaledHudDimension(kHudWidth, scale);
        const int height = ScaledHudDimension(kHudFrameHeight, scale);
        assert(ValidHudFrameSize(width, height, width * 4));
        assert(width * height * 4 <= kHudMaxFrameBytes);
        for (auto viewport : {FrameSize{1920, 1080}, FrameSize{3840, 2160}, FrameSize{200, 100}}) {
            const auto fitted = FitHudFrame(width, height, viewport.width, viewport.height);
            assert(fitted.width > 0 && fitted.height > 0);
            assert(fitted.width <= viewport.width && fitted.height <= viewport.height);
        }
    }
#ifdef _WIN32
    // Match the readers and writer's compact stride/size contract at 300%.
    auto *shared = new HudFrameShared{};
    auto *scratch = new std::uint8_t[kHudMaxFrameBytes]{};
    InitializeHudFrame(shared, GetCurrentProcessId());
    FrameSize size{};
    LONG sequence = 0;
    assert(!ReadHudFrame(shared, -1, scratch, size, sequence));
    shared->width = 435;
    shared->height = 240;
    shared->stride = 435 * 4;
    shared->pixels[1][0] = 42;
    shared->pixels[1][kHudMaxFrameBytes - 1] = 99;
    InterlockedExchange(&shared->activeIndex, 1);
    InterlockedExchange(&shared->sequence, 2);
    assert(ReadHudFrame(shared, -1, scratch, size, sequence));
    assert(sequence == 2 && size.width == 435 && size.height == 240);
    assert(scratch[0] == 42 && scratch[kHudMaxFrameBytes - 1] == 99);
    assert(!ReadHudFrame(shared, 2, scratch, size, sequence));
    InterlockedExchange(&shared->sequence, 3);
    assert(!ReadHudFrame(shared, 2, scratch, size, sequence));
    delete[] scratch;
    delete shared;
#endif
}
