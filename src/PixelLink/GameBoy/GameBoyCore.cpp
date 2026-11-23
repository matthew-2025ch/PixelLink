#include <array>
#include <fstream>
#include <stdexcept>

#include <PixelLink/GameBoy/GameBoyCore.hpp>

namespace PixelLink::GameBoy {
namespace {
const Core::CoreInfo INFO{"gb", "Game Boy", "dmg-1", {".gb", ".gbc", ".rom", ".bin"}, 4'194'304.0 / 70'224, 1};
bool Battery(const unsigned char type) {
    switch (type) {
    case 3: case 0x0F: case 0x10: case 0x13: case 0x1B: case 0x1E: return true;
    default: return false;
    }
}
}
const Core::CoreInfo& GameBoyCore::Info() const noexcept { return INFO; }
const Core::CoreInfo& GameBoyCoreFactory::Info() const noexcept { return INFO; }

Core::ROMInfo GameBoyCoreFactory::Inspect(const std::filesystem::path& path) const {
    std::ifstream file(path, std::ios::binary);
    std::array<unsigned char, 0x150> bytes{};
    if (!file.read(reinterpret_cast<char*>(bytes.data()), bytes.size())) throw std::runtime_error("ROM 文件头不完整或无法读取");
    if (bytes[0x148] > 8 || bytes[0x149] > 5) throw std::runtime_error("无效的 Game Boy ROM 文件头");
    if (std::filesystem::file_size(path) < (std::uintmax_t{32768} << bytes[0x148])) throw std::runtime_error("ROM 文件不完整");
    if (bytes[0x143] == 0xC0) throw std::runtime_error("此游戏需要 Game Boy Color，目前核心支持 DMG");
    const auto type = bytes[0x147];
    switch (type) {
    case 0x00: case 0x01: case 0x02: case 0x03:
    case 0x0F: case 0x10: case 0x11: case 0x12: case 0x13:
    case 0x19: case 0x1A: case 0x1B: case 0x1C: case 0x1D: case 0x1E: break;
    default: throw std::runtime_error("此卡带控制器暂不支持");
    }
    Core::ROMInfo result;
    result.coreId = INFO.id;
    for (std::size_t i = 0x134; i < (bytes[0x143] & 0x80 ? 0x13F : 0x144); ++i) {
        if (!bytes[i]) break;
        result.title += bytes[i] >= 32 && bytes[i] < 127 ? static_cast<char>(bytes[i]) : '?';
    }
    result.system = bytes[0x143] == 0x80 ? "Game Boy / Color 兼容" : "Game Boy";
    result.mapper = type == 0 ? "ROM ONLY" : type <= 3 ? "MBC1" : type <= 0x13 ? "MBC3" : "MBC5";
    result.battery = Battery(type);
    constexpr std::array<std::uintmax_t, 6> RAM{0, 2048, 8192, 32768, 131072, 65536};
    result.ramBytes = RAM[bytes[0x149]];
    // Reserve companion names even for ROM-only imports to avoid collisions
    // with an existing user's save. Inspection never reads/writes those files.
    result.saveExtensions = {".sav", ".rtc"};
    return result;
}

std::unique_ptr<Core::IEmulatorCore> GameBoyCoreFactory::Create() const { return std::make_unique<GameBoyCore>(); }
void GameBoyCore::LoadROM(const std::filesystem::path& path, const Core::LoadOptions& options) {
    (void)GameBoyCoreFactory{}.Inspect(path);
    auto next = std::make_unique<GameBoy>();
    next->LoadROM(path, options.saveDirectory);
    machine_ = std::move(next); remainder_ = 0; UpdateVideo();
}
void GameBoyCore::RunFrame() {
    while (remainder_ < 70'224) remainder_ += static_cast<std::uint32_t>(machine_->Step());
    remainder_ -= 70'224; UpdateVideo();
}
void GameBoyCore::UpdateVideo() noexcept {
    constexpr std::array<std::uint32_t, 4> colors{0xFFFFFFFFu, 0xFFAAAAAAu, 0xFF555555u, 0xFF000000u};
    const auto& frame = machine_->GetPPU().GetFramebuffer();
    for (std::size_t i = 0; i < frame.size(); ++i) pixels_[i] = colors[frame[i] & 3];
}
Core::VideoFrame GameBoyCore::Video() const noexcept { return {pixels_, PPU::SCREEN_WIDTH, PPU::SCREEN_HEIGHT}; }
void GameBoyCore::SetInput(const std::uint32_t port, const Core::InputState& state) noexcept {
    if (port != 0) return;
    machine_->SetButton(JoypadButton::A, state.a); machine_->SetButton(JoypadButton::B, state.b);
    machine_->SetButton(JoypadButton::Start, state.start); machine_->SetButton(JoypadButton::Select, state.select);
    machine_->SetButton(JoypadButton::Up, state.up); machine_->SetButton(JoypadButton::Down, state.down);
    machine_->SetButton(JoypadButton::Left, state.left); machine_->SetButton(JoypadButton::Right, state.right);
}
bool GameBoyCore::ConfigureAudio(const int sampleRate, const bool capture) noexcept {
    if (sampleRate < 8'000 || sampleRate > 192'000) return false;
    if (!machine_->GetAPU().SetSampleRate(static_cast<std::uint32_t>(sampleRate))) return false;
    machine_->GetAPU().SetSampleCaptureEnabled(capture); return true;
}
std::vector<float> GameBoyCore::TakeAudio() { return machine_->GetAPU().TakeSamples(); }
bool GameBoyCore::HasPersistentSave() const noexcept { return Battery(machine_->GetCartridge().Header().type); }
void GameBoyCore::Save() { machine_->GetCartridge().Save(); }
} // namespace PixelLink::GameBoy
