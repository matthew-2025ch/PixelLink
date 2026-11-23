#pragma once

#include <array>

#include <PixelLink/Core/EmulatorCore.hpp>
#include <PixelLink/GameBoy/GameBoy.hpp>

namespace PixelLink::GameBoy {

class GameBoyCore final : public Core::IEmulatorCore {
public:
    [[nodiscard]] const Core::CoreInfo& Info() const noexcept override;
    void LoadROM(const std::filesystem::path& path, const Core::LoadOptions& options = {}) override;
    void RunFrame() override;
    [[nodiscard]] Core::VideoFrame Video() const noexcept override;
    void SetInput(std::uint32_t port, const Core::InputState& state) noexcept override;
    bool ConfigureAudio(int sampleRate, bool capture) noexcept override;
    [[nodiscard]] std::vector<float> TakeAudio() override;
    [[nodiscard]] bool HasPersistentSave() const noexcept override;
    void Save() override;
    // Machine-specific diagnostics belong to the adapter, never the frontend.
    [[nodiscard]] GameBoy& Machine() noexcept { return *machine_; }
private:
    std::unique_ptr<GameBoy> machine_ = std::make_unique<GameBoy>();
    std::uint32_t remainder_ = 0;
    std::array<std::uint32_t, PPU::FRAMEBUFFER_SIZE> pixels_{};
    void UpdateVideo() noexcept;
};

class GameBoyCoreFactory final : public Core::ICoreFactory {
public:
    [[nodiscard]] const Core::CoreInfo& Info() const noexcept override;
    [[nodiscard]] Core::ROMInfo Inspect(const std::filesystem::path& path) const override;
    [[nodiscard]] std::unique_ptr<Core::IEmulatorCore> Create() const override;
};

// Explicit diagnostic downcast for GB-specific tests/tools.
inline GameBoy& GetMachine(Core::IEmulatorCore& core) {
    return dynamic_cast<GameBoyCore&>(core).Machine();
}
} // namespace PixelLink::GameBoy
