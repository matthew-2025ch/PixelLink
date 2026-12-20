#pragma once

#include <cstdint>
#include <filesystem>
#include <string>

namespace PixelLink::NES {
enum class Region { NTSC, PAL, Dendy };

struct ROMDescription {
    std::uint16_t mapper = 0;
    std::uint8_t submapper = 0;
    std::uint32_t prgBytes = 0, chrBytes = 0, prgRAMBytes = 0, chrRAMBytes = 0;
    bool nes20 = false, battery = false, trainer = false;
    bool verticalMirroring = false, fourScreen = false;
    Region region = Region::NTSC;
    [[nodiscard]] std::string MapperName() const;
    [[nodiscard]] double FramesPerSecond() const noexcept;
};

// Only reads and validates metadata; never creates a core or touches saves.
[[nodiscard]] ROMDescription InspectROM(const std::filesystem::path& path);
}
