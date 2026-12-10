// SPDX-License-Identifier: GPL-3.0-or-later
// The decoding of DXT5 blocks, as the system's RCOs keep some of their images, on the PC.
#include "../Check.h"
#include "Dxt5Bytes.h"

extern "C"
{
#include "dxt5.h"
}

#include <cstddef>
#include <cstdint>
#include <vector>

namespace
{
const std::uint16_t kRed = 0xf800;
const std::uint16_t kGreen = 0x07e0;

/** A pixel of decoded rows, width pixels wide. */
std::vector<std::uint8_t> PixelAt(const std::vector<std::uint8_t> &rgba, std::uint32_t width,
                                  std::uint32_t x, std::uint32_t y)
{
    const auto at = rgba.begin() + (y * width + x) * 4;
    return std::vector<std::uint8_t>(at, at + 4);
}

std::vector<std::uint8_t> Decode(const Bytes &blocks, std::uint32_t width, std::uint32_t height)
{
    std::vector<std::uint8_t> rgba(std::size_t{width} * height * 4, 0x5a);
    dxt5_decode(blocks.data(), width, height, rgba.data());
    return rgba;
}
} // namespace

TEST(Dxt5ColoursAreTheEndsAndTheThirdsBetweenThem)
{
    const auto rgba = Decode(Dxt5Block(255, 255, {}, kRed, kGreen, {0, 1, 2, 3}), 4, 4);
    CHECK(PixelAt(rgba, 4, 0, 0) == std::vector<std::uint8_t>({255, 0, 0, 255}));
    CHECK(PixelAt(rgba, 4, 1, 0) == std::vector<std::uint8_t>({0, 255, 0, 255}));
    CHECK(PixelAt(rgba, 4, 2, 0) == std::vector<std::uint8_t>({170, 85, 0, 255}));
    CHECK(PixelAt(rgba, 4, 3, 0) == std::vector<std::uint8_t>({85, 170, 0, 255}));
    // The second row's first pixel takes the fifth index: the block's rows are 4 pixels.
    CHECK(PixelAt(rgba, 4, 0, 1) == std::vector<std::uint8_t>({255, 0, 0, 255}));
}

TEST(Dxt5AlphaHasSixStepsBetweenFallingEnds)
{
    const auto rgba = Decode(Dxt5Block(200, 60, {0, 1, 2, 3, 4, 5, 6, 7}, kRed, kRed, {}), 4, 4);
    const std::uint8_t alphas[] = {200, 60, 180, 160, 140, 120, 100, 80};
    for (std::uint32_t i = 0; i < 8; ++i)
    {
        CHECK_EQUAL(alphas[i], PixelAt(rgba, 4, i % 4, i / 4)[3]);
    }
}

TEST(Dxt5AlphaHasFourStepsBetweenRisingEndsAndTransparentAndOpaque)
{
    const auto rgba = Decode(Dxt5Block(40, 240, {0, 1, 2, 3, 4, 5, 6, 7}, kRed, kRed, {}), 4, 4);
    const std::uint8_t alphas[] = {40, 240, 80, 120, 160, 200, 0, 255};
    for (std::uint32_t i = 0; i < 8; ++i)
    {
        CHECK_EQUAL(alphas[i], PixelAt(rgba, 4, i % 4, i / 4)[3]);
    }
}

TEST(Dxt5EdgeBlocksOverhangThePicture)
{
    CHECK_EQUAL(32u, dxt5_bytes(5, 3));
    CHECK_EQUAL(16u, dxt5_bytes(4, 4));
    Bytes blocks = Dxt5Block(255, 255, {}, kRed, kRed, {});
    const Bytes green = Dxt5Block(255, 255, {}, kGreen, kGreen, {});
    blocks.insert(blocks.end(), green.begin(), green.end());
    const auto rgba = Decode(blocks, 5, 3);
    CHECK(PixelAt(rgba, 5, 3, 2) == std::vector<std::uint8_t>({255, 0, 0, 255}));
    CHECK(PixelAt(rgba, 5, 4, 2) == std::vector<std::uint8_t>({0, 255, 0, 255}));
}
