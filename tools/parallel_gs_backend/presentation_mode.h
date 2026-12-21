#pragma once
#include "runtime/gs/display_sync.h"
#include <vulkan/vulkan.h>
#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <vector>

namespace reo_gpu_present {
// present_native.frag flag bits 2:4 (scaler) and 29:31 (sharpening), shared by every presenter.
// REO_UPSCALE_FILTER: bicubic | lanczos (anything else keeps the classic path).
// REO_SHARPENING: 0..7 (0 = off).
inline uint32_t qualityFlags() {
    const char* filter = std::getenv("REO_UPSCALE_FILTER");
    uint32_t scaler = 0;
    if (filter && std::strcmp(filter, "bicubic") == 0)
        scaler = 1;
    else if (filter && std::strcmp(filter, "lanczos") == 0)
        scaler = 2;
    uint32_t sharpen = 0;
    if (const char* value = std::getenv("REO_SHARPENING"))
        sharpen = uint32_t(std::clamp(std::atoi(value), 0, 7));
    return (scaler << 2u) | (sharpen << 29u);
}
// present_picture.glsl block (zero = unchanged): contrast %, saturation % + 1, screen overlay
// (1 scanlines, 2 CRT, 3 curved CRT, 4 LCD grid) and its strength %, from REO_CONTRAST (0.5-1.5),
// REO_SATURATION (0-2), REO_SCREEN_OVERLAY (none|scanlines|crt|curved-crt|lcd) and
// REO_OVERLAY_STRENGTH (10-100).
struct PictureBlock { uint32_t contrast = 0, saturation = 0, overlay = 0, strength = 0; };
inline PictureBlock pictureBlock() {
    const auto number = [](const char* name, float minimum, float maximum, float fallback) {
        const char* value = std::getenv(name);
        char* end = nullptr;
        const float parsed = value ? std::strtof(value, &end) : fallback;
        if (value && (end == value || *end || !(parsed == parsed))) return fallback;
        return std::clamp(parsed, minimum, maximum);
    };
    PictureBlock block;
    block.contrast = uint32_t(number("REO_CONTRAST", 0.5f, 1.5f, 1.0f) * 100.0f + 0.5f);
    block.saturation = uint32_t(number("REO_SATURATION", 0.0f, 2.0f, 1.0f) * 100.0f + 0.5f) + 1u;
    static const char* const overlays[] = {"none", "scanlines", "crt", "curved-crt", "lcd"};
    if (const char* overlay = std::getenv("REO_SCREEN_OVERLAY"))
        for (uint32_t i = 1; i < 5; ++i)
            if (std::strcmp(overlay, overlays[i]) == 0) block.overlay = i;
    block.strength = uint32_t(number("REO_OVERLAY_STRENGTH", 10.0f, 100.0f, 50.0f) + 0.5f);
    return block;
}
inline const char* pictureOverlayName(uint32_t overlay) {
    static const char* const names[] = {"none", "scanlines", "crt", "curved-crt", "lcd"};
    return overlay < 5 ? names[overlay] : "none";
}
inline VkPresentModeKHR selectPresentMode(reo::display_sync::Mode mode,
                                          const std::vector<VkPresentModeKHR>& available) {
    const auto has = [&](VkPresentModeKHR candidate) {
        return std::find(available.begin(), available.end(), candidate) != available.end();
    };
    if (mode == reo::display_sync::Mode::Off) {
        if (has(VK_PRESENT_MODE_IMMEDIATE_KHR))
            return VK_PRESENT_MODE_IMMEDIATE_KHR;
        if (has(VK_PRESENT_MODE_MAILBOX_KHR))
            return VK_PRESENT_MODE_MAILBOX_KHR;
    }
    if (mode == reo::display_sync::Mode::Adaptive && has(VK_PRESENT_MODE_FIFO_RELAXED_KHR))
        return VK_PRESENT_MODE_FIFO_RELAXED_KHR;
    return VK_PRESENT_MODE_FIFO_KHR;
}
inline VkPresentModeKHR configuredPresentMode(const std::vector<VkPresentModeKHR>& available) {
    const auto mode = reo::display_sync::configured();
    const auto selected = selectPresentMode(mode, available);
    std::fprintf(stderr, "[DISPLAY-SYNC] Vulkan requested=%s present-mode=%d\n",
                 reo::display_sync::name(mode), int(selected));
    return selected;
}
// Granite's DXGIInteropSwapchain requires importing a D3D12 timeline fence
// (handle type 0x8) and a shared D3D12 render target (handle type 0x40) into
// Vulkan. Some Windows Vulkan drivers (e.g. Intel Iris Xe 0.404.1994, #104)
// support Vulkan 1.3 and VK_KHR_win32_surface/VK_KHR_swapchain but not D3D12
// external handle import, and Granite's init_interop_device returns EXIT_FAILURE
// (1 -> true) when timeline fence creation fails. Pre-check both capabilities.
inline constexpr bool supportsDxgiExternalHandles(
    bool deviceLuidValid, bool supportsExternal, bool timelineSemaphore,
    VkExternalSemaphoreFeatureFlags d3d12FenceFeatures, bool d3d12ImageFormatSupported,
    VkExternalMemoryFeatureFlags d3d12ResourceMemoryFeatures) noexcept {
    return deviceLuidValid && supportsExternal && timelineSemaphore &&
           (d3d12FenceFeatures & VK_EXTERNAL_SEMAPHORE_FEATURE_IMPORTABLE_BIT) != 0 &&
           d3d12ImageFormatSupported &&
           (d3d12ResourceMemoryFeatures & VK_EXTERNAL_MEMORY_FEATURE_IMPORTABLE_BIT) != 0;
}
} // namespace reo_gpu_present
