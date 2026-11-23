#pragma once

#include <cstdint>
#include <filesystem>
#include <memory>
#include <span>
#include <string>
#include <vector>

namespace PixelLink::Core {

struct InputState {
    bool a = false, b = false, start = false, select = false;
    bool up = false, down = false, left = false, right = false;
    // Additional buttons for systems with larger controllers.
    bool x = false, y = false, l = false, r = false;
};

struct CoreInfo {
    std::string id;
    std::string name;
    std::string version;
    std::vector<std::string> extensions;
    double framesPerSecond = 60.0;
    std::uint32_t inputPorts = 1;
};

struct ROMInfo {
    std::string coreId, title, system, mapper;
    bool battery = false;
    std::uintmax_t ramBytes = 0;
    // Relative companion suffixes owned by this core, also used on import.
    std::vector<std::string> saveExtensions;
};

// ARGB8888 words in host memory; the view remains valid until the next core
// mutation. Each core converts its native palette/pixel format at this boundary.
struct VideoFrame {
    std::span<const std::uint32_t> pixels;
    int width = 0, height = 0;
};

struct LoadOptions {
    // Empty preserves saves beside the ROM. Multiplayer hosts supply a unique
    // directory per game/player/profile; loading never copies a user's save.
    std::filesystem::path saveDirectory;
};

// No SDL, window, audio device, network socket or wall-clock ownership here.
// Core instances own independent machine state and persistent game data.
class IEmulatorCore {
public:
    virtual ~IEmulatorCore() = default;
    [[nodiscard]] virtual const CoreInfo& Info() const noexcept = 0;
    virtual void LoadROM(const std::filesystem::path& path, const LoadOptions& options = {}) = 0;
    virtual void RunFrame() = 0;
    [[nodiscard]] virtual VideoFrame Video() const noexcept = 0;
    virtual void SetInput(std::uint32_t port, const InputState& state) noexcept = 0;
    // Cores produce interleaved stereo float PCM at the requested rate.
    virtual bool ConfigureAudio(int sampleRate, bool capture) noexcept = 0;
    [[nodiscard]] virtual std::vector<float> TakeAudio() = 0;
    [[nodiscard]] virtual bool HasPersistentSave() const noexcept = 0;
    virtual void Save() = 0;
};

class ICoreFactory {
public:
    virtual ~ICoreFactory() = default;
    [[nodiscard]] virtual const CoreInfo& Info() const noexcept = 0;
    // Metadata/validation only: must never instantiate a writable cartridge.
    [[nodiscard]] virtual ROMInfo Inspect(const std::filesystem::path& path) const = 0;
    [[nodiscard]] virtual std::unique_ptr<IEmulatorCore> Create() const = 0;
};

} // namespace PixelLink::Core
