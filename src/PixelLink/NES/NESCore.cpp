#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <fstream>
#include <stdexcept>
#include <utility>

#include <PixelLink/NES/NESCore.hpp>
#include <PixelLink/NES/ROM.hpp>

#include "Backend.h"

namespace PixelLink::NES {
namespace {
const Core::CoreInfo INFO{"nes", "FC / NES", "binjnes-e2f5871-pl1", {".nes"}, 21'477'272.0 / 357'366, 2};
std::string UTF8(const std::filesystem::path& path) {
    const auto value = path.u8string();
    return {reinterpret_cast<const char*>(value.data()), value.size()};
}
struct BackendDeleter { void operator()(PLNESBackend* value) const noexcept { pl_nes_destroy(value); } };
}
struct NESCore::Impl {
    Core::CoreInfo info = INFO;
    ROMDescription description;
    std::vector<std::uint8_t> rom;
    std::unique_ptr<PLNESBackend, BackendDeleter> backend;
    std::filesystem::path savePath;
    std::vector<std::uint32_t> pixels = std::vector<std::uint32_t>(256 * 240, 0xFF000000u);
    std::vector<float> samples;
    std::array<float, 8192> mono{};
    int sampleRate = 48'000;
    bool capture = false;
};

NESCore::NESCore() : impl_(std::make_unique<Impl>()) {}
NESCore::~NESCore() { try { Save(); } catch (...) {} }
const Core::CoreInfo& NESCore::Info() const noexcept { return impl_->info; }
const Core::CoreInfo& NESCoreFactory::Info() const noexcept { return INFO; }
std::unique_ptr<Core::IEmulatorCore> NESCoreFactory::Create() const { return std::make_unique<NESCore>(); }

Core::ROMInfo NESCoreFactory::Inspect(const std::filesystem::path& path) const {
    const auto description = InspectROM(path);
    const auto system = description.region == Region::NTSC ? "FC / NES · NTSC" : description.region == Region::PAL ? "NES · PAL" : "FC · Dendy";
    return {INFO.id, UTF8(path.stem()), system, description.MapperName(), description.battery,
            description.prgRAMBytes, {".sav"}};
}

void NESCore::LoadROM(const std::filesystem::path& path, const Core::LoadOptions& options) {
    const auto description = InspectROM(path);
    const auto size = std::filesystem::file_size(path);
    if (size > 16 * 1024 * 1024) throw std::runtime_error("NES ROM 文件超过 16 MB 限制");
    auto next = std::make_unique<Impl>();
    next->description = description;
    next->sampleRate = impl_->sampleRate; next->capture = impl_->capture;
    next->info.framesPerSecond = description.FramesPerSecond();
    next->rom.resize(static_cast<std::size_t>(size));
    std::ifstream file(path, std::ios::binary);
    if (!file.read(reinterpret_cast<char*>(next->rom.data()), next->rom.size())) throw std::runtime_error("无法完整读取 NES ROM");
    const auto prgOffset = 16 + (description.trainer ? 512 : 0);
    PLNESConfig config{};
    config.prg = next->rom.data() + prgOffset;
    config.chr = description.chrBytes == 0 ? nullptr : config.prg + description.prgBytes;
    config.trainer = description.trainer ? next->rom.data() + 16 : nullptr;
    config.prg_bytes = description.prgBytes; config.chr_bytes = description.chrBytes;
    config.prg_ram_bytes = description.prgRAMBytes; config.chr_ram_bytes = description.chrRAMBytes;
    config.mapper = description.mapper; config.submapper = description.submapper;
    config.region = static_cast<std::uint8_t>(description.region);
    config.vertical_mirroring = description.verticalMirroring; config.four_screen = description.fourScreen;
    config.battery = description.battery; config.sample_rate = next->sampleRate;
    next->backend.reset(pl_nes_create(&config));
    if (!next->backend) throw std::runtime_error("FC/NES 核心初始化失败");
    const auto absolute = std::filesystem::absolute(path);
    next->savePath = options.saveDirectory.empty() ? absolute : std::filesystem::absolute(options.saveDirectory) / absolute.filename();
    next->savePath.replace_extension(".sav");
    // Save an existing instance before replacing it, including reloads of the
    // same ROM/profile. A failed save leaves the old machine available to retry.
    Save();
    const auto saveSize = pl_nes_save_size(next->backend.get());
    if (saveSize != 0 && std::filesystem::exists(next->savePath)) {
        if (std::filesystem::file_size(next->savePath) != saveSize) throw std::runtime_error("NES 电池存档大小不匹配");
        std::vector<std::uint8_t> data(saveSize);
        std::ifstream save(next->savePath, std::ios::binary);
        if (!save.read(reinterpret_cast<char*>(data.data()), data.size())) throw std::runtime_error("无法读取 NES 电池存档");
        pl_nes_read_save(next->backend.get(), data.data());
    }
    impl_ = std::move(next);
}
void NESCore::RunFrame() {
    if (!impl_->backend) throw std::runtime_error("尚未加载 NES ROM");
    std::size_t count = 0;
    if (!pl_nes_run_frame(impl_->backend.get(), impl_->mono.data(), impl_->mono.size(), &count))
        throw std::runtime_error("NES 核心遇到无效指令或无法完成一帧，游戏已暂停");
    pl_nes_video(impl_->backend.get(), impl_->pixels.data());
    if (impl_->capture) {
        // Bound undrained capture to approximately one second of stereo PCM.
        const auto maximum = static_cast<std::size_t>(impl_->sampleRate) * 2;
        if (impl_->samples.size() + count * 2 > maximum) impl_->samples.clear();
        impl_->samples.reserve(impl_->samples.size() + count * 2);
        for (std::size_t i = 0; i < count; ++i) {
            const float value = impl_->mono[i];
            if (!std::isfinite(value)) throw std::runtime_error("NES 核心产生了无效音频");
            const auto sample = std::clamp(value, -1.0f, 1.0f);
            impl_->samples.push_back(sample); impl_->samples.push_back(sample);
        }
    }
}
Core::VideoFrame NESCore::Video() const noexcept { return {impl_->pixels, 256, 240}; }
void NESCore::SetInput(const std::uint32_t port, const Core::InputState& state) noexcept {
    if (!impl_->backend || port >= 2) return;
    const auto buttons = static_cast<std::uint8_t>(static_cast<unsigned>(state.a) | (state.b << 1) | (state.select << 2) | (state.start << 3) |
        (state.up << 4) | (state.down << 5) | (state.left << 6) | (state.right << 7));
    pl_nes_input(impl_->backend.get(), port, buttons);
}
bool NESCore::ConfigureAudio(const int sampleRate, const bool capture) noexcept {
    if (sampleRate < 8'000 || sampleRate > 192'000) return false;
    impl_->sampleRate = sampleRate; impl_->capture = capture; impl_->samples.clear();
    if (impl_->backend) pl_nes_audio(impl_->backend.get(), sampleRate);
    return true;
}
std::vector<float> NESCore::TakeAudio() { auto result = std::move(impl_->samples); impl_->samples.clear(); return result; }
bool NESCore::HasPersistentSave() const noexcept { return impl_->backend && pl_nes_save_size(impl_->backend.get()) != 0; }
std::uint8_t NESCore::PeekMemory(const std::uint16_t address) const noexcept { return impl_->backend ? pl_nes_peek(impl_->backend.get(), address) : 0; }
void NESCore::Save() {
    if (!HasPersistentSave()) return;
    const auto size = pl_nes_save_size(impl_->backend.get());
    std::vector<std::uint8_t> data(size); pl_nes_write_save(impl_->backend.get(), data.data());
    std::filesystem::create_directories(impl_->savePath.parent_path());
    auto temporary = impl_->savePath;
    temporary += "." + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()) + ".tmp";
    try {
        std::ofstream file(temporary, std::ios::binary | std::ios::trunc);
        if (!file.write(reinterpret_cast<const char*>(data.data()), data.size())) throw std::runtime_error("无法写入 NES 电池存档");
        file.close();
        if (!file) throw std::runtime_error("无法完成 NES 电池存档写入");
        std::filesystem::rename(temporary, impl_->savePath);
    } catch (...) {
        std::error_code ignored; std::filesystem::remove(temporary, ignored); throw;
    }
}
}
