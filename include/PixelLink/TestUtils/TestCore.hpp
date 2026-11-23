#pragma once

#include <array>
#include <fstream>
#include <stdexcept>

#include <PixelLink/Core/EmulatorCore.hpp>

namespace PixelLink::TestUtils {
// Deliberately a test double, never registered by the application. Verifies NES
// sized video/two controllers without implying a working NES implementation.
inline const Core::CoreInfo TEST_CORE_INFO{"test.nes", "NES 测试替身", "1", {".nes"}, 50.0, 2};
class TestCore final : public Core::IEmulatorCore {
public:
    std::array<Core::InputState, 2> inputs{};
    unsigned frames = 0;
    unsigned saves = 0;
    std::filesystem::path path;
    const Core::CoreInfo& Info() const noexcept override { return TEST_CORE_INFO; }
    void LoadROM(const std::filesystem::path& source, const Core::LoadOptions& = {}) override { path = source; frames = 0; }
    void RunFrame() override {
        ++frames;
        width_ = frames % 2 ? 320 : 256;
        pixels_.assign(static_cast<std::size_t>(width_) * 240, 0xFFBD93F9u);
    }
    Core::VideoFrame Video() const noexcept override { return {pixels_, width_, 240}; }
    void SetInput(std::uint32_t port, const Core::InputState& input) noexcept override { if (port < inputs.size()) inputs[port] = input; }
    bool ConfigureAudio(int rate, bool capture) noexcept override { capture_ = capture; return rate >= 8'000 && rate <= 192'000; }
    std::vector<float> TakeAudio() override { return capture_ ? std::vector<float>{0.2f, -0.2f} : std::vector<float>{}; }
    bool HasPersistentSave() const noexcept override { return false; }
    void Save() override { ++saves; }
private:
    int width_ = 256;
    std::vector<std::uint32_t> pixels_ = std::vector<std::uint32_t>(256 * 240, 0xFFBD93F9u);
    bool capture_ = false;
};
class TestCoreFactory final : public Core::ICoreFactory {
public:
    const Core::CoreInfo& Info() const noexcept override { return TEST_CORE_INFO; }
    Core::ROMInfo Inspect(const std::filesystem::path& path) const override {
        std::ifstream stream(path, std::ios::binary);
        std::array<char, 7> bytes{};
        if (!stream.read(bytes.data(), bytes.size()) || std::string(bytes.data(), bytes.size()) != "FAKENES")
            throw std::runtime_error("Invalid test-only NES ROM");
        return {TEST_CORE_INFO.id, "架构测试", "NES 测试替身", "TEST", false, 0, {".state"}};
    }
    std::unique_ptr<Core::IEmulatorCore> Create() const override { return std::make_unique<TestCore>(); }
};
}
