#pragma once

#include <memory>

#include <PixelLink/Core/EmulatorCore.hpp>

namespace PixelLink::NES {
class NESCore final : public Core::IEmulatorCore {
public:
    NESCore();
    ~NESCore() override;
    NESCore(const NESCore&) = delete;
    NESCore& operator=(const NESCore&) = delete;
    [[nodiscard]] const Core::CoreInfo& Info() const noexcept override;
    void LoadROM(const std::filesystem::path& path, const Core::LoadOptions& options = {}) override;
    void RunFrame() override;
    [[nodiscard]] Core::VideoFrame Video() const noexcept override;
    void SetInput(std::uint32_t port, const Core::InputState& state) noexcept override;
    bool ConfigureAudio(int sampleRate, bool capture) noexcept override;
    [[nodiscard]] std::vector<float> TakeAudio() override;
    [[nodiscard]] bool HasPersistentSave() const noexcept override;
    void Save() override;
    // Read-only diagnostics for bounded ROM tests. Device registers are excluded.
    [[nodiscard]] std::uint8_t PeekMemory(std::uint16_t address) const noexcept;
private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};

class NESCoreFactory final : public Core::ICoreFactory {
public:
    [[nodiscard]] const Core::CoreInfo& Info() const noexcept override;
    [[nodiscard]] Core::ROMInfo Inspect(const std::filesystem::path& path) const override;
    [[nodiscard]] std::unique_ptr<Core::IEmulatorCore> Create() const override;
};
}
