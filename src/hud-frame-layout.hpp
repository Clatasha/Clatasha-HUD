#pragma once

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstring>

namespace ClatashaHudFrame {

// The design is expressed in these logical coordinates. Scale changes the
// drawing surface and texture resolution, not the layout of the indicators.
inline constexpr int kHudWidth = 145;
inline constexpr int kHudHeight = 52;
inline constexpr int kRecordingWarningHeight = 28;
inline constexpr int kHudFrameHeight = kHudHeight + kRecordingWarningHeight;
inline constexpr int kHudMinScale = 75;
inline constexpr int kHudDefaultScale = 100;
inline constexpr int kHudMaxScale = 300;

constexpr int ClampHudScale(int percent)
{
    return std::clamp(percent, kHudMinScale, kHudMaxScale);
}

constexpr int ScaledHudDimension(int dimension, int percent)
{
    return (dimension * ClampHudScale(percent) + 50) / 100;
}

inline constexpr int kHudMaxWidth = ScaledHudDimension(kHudWidth, kHudMaxScale);
inline constexpr int kHudMaxFrameHeight =
    ScaledHudDimension(kHudFrameHeight, kHudMaxScale);
inline constexpr int kHudMaxFrameBytes = kHudMaxWidth * kHudMaxFrameHeight * 4;

struct FrameSize {
    int width;
    int height;
};

constexpr FrameSize FitHudFrame(int width, int height,
                               int availableWidth, int availableHeight)
{
    if (availableWidth <= 0 || availableHeight <= 0)
        return {0, 0};
    if (width <= availableWidth && height <= availableHeight)
        return {width, height};
    if (static_cast<std::int64_t>(availableWidth) * height <=
        static_cast<std::int64_t>(availableHeight) * width) {
        return {availableWidth, std::max(1, height * availableWidth / width)};
    }
    return {std::max(1, width * availableHeight / height), availableHeight};
}

constexpr bool ValidHudFrameSize(std::uint32_t width, std::uint32_t height,
                                 std::uint32_t stride)
{
    return width >= static_cast<std::uint32_t>(ScaledHudDimension(kHudWidth, kHudMinScale)) &&
           width <= static_cast<std::uint32_t>(kHudMaxWidth) &&
           height >= static_cast<std::uint32_t>(ScaledHudDimension(kHudFrameHeight, kHudMinScale)) &&
           height <= static_cast<std::uint32_t>(kHudMaxFrameHeight) &&
           stride == width * 4;
}

} // namespace ClatashaHudFrame

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

namespace ClatashaHudFrame {

inline constexpr std::uint32_t kHudFrameMagic = 0x52464843; // CHFR
inline constexpr std::uint32_t kHudFrameVersion = 4;

// Use a versioned mapping name so a game still running the v3 hook cannot
// accidentally interpret the larger double buffers in the new layout.
inline constexpr wchar_t kHudFrameMappingName[] = L"Local\\ClatashaHUD_FRAME_V4_%lu";

struct alignas(8) HudFrameShared {
    std::uint32_t magic;
    std::uint32_t version;
    std::uint32_t pid;
    std::uint32_t width;
    std::uint32_t height;
    std::uint32_t stride;
    volatile LONG sequence;
    volatile LONG activeIndex;
    std::uint8_t pixels[2][kHudMaxFrameBytes];
};

inline void InitializeHudFrame(HudFrameShared *shared, DWORD pid)
{
    ZeroMemory(shared, sizeof(*shared));
    shared->magic = kHudFrameMagic;
    shared->version = kHudFrameVersion;
    shared->pid = pid;
    shared->width = kHudWidth;
    shared->height = kHudFrameHeight;
    shared->stride = kHudWidth * 4;
}

// The writer publishes dimensions and a compact pixel buffer under a single
// sequence. Retain the previous good texture if a scale change races a read.
inline bool ReadHudFrame(HudFrameShared *shared, LONG lastSequence,
                         std::uint8_t *scratch, FrameSize &size, LONG &sequence)
{
    if (!shared || shared->magic != kHudFrameMagic ||
        shared->version != kHudFrameVersion ||
        shared->pid != GetCurrentProcessId())
        return false;

    const LONG before = InterlockedCompareExchange(&shared->sequence, 0, 0);
    if (before == 0 || (before & 1) != 0 || before == lastSequence)
        return false;

    const auto width = shared->width;
    const auto height = shared->height;
    const auto stride = shared->stride;
    if (!ValidHudFrameSize(width, height, stride))
        return false;

    const LONG index = InterlockedCompareExchange(&shared->activeIndex, 0, 0) & 1;
    std::memcpy(scratch, shared->pixels[index],
                static_cast<std::size_t>(stride) * height);
    MemoryBarrier();

    const LONG after = InterlockedCompareExchange(&shared->sequence, 0, 0);
    if (after != before || (after & 1) != 0)
        return false;

    size = {static_cast<int>(width), static_cast<int>(height)};
    sequence = after;
    return true;
}

} // namespace ClatashaHudFrame
#endif
