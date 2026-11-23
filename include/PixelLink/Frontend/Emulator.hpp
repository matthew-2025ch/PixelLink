#pragma once

#include <filesystem>
#include <memory>
#include <span>

#include <PixelLink/Core/CoreRegistry.hpp>

struct SDL_AudioStream;
union SDL_Event;
struct SDL_FRect;
struct SDL_Renderer;
struct SDL_Texture;

namespace PixelLink::Frontend {

// SDL presentation/input adapter for any registered console. SDL initialization,
// event polling, renderer lifetime and presentation remain the host's concern.
class Emulator {
public:
    using InputState = PixelLink::Core::InputState;
    struct AudioConfig { int sampleRate = 48'000; int channels = 2; };

    explicit Emulator(std::shared_ptr<const PixelLink::Core::CoreRegistry> registry = {});
    ~Emulator();
    Emulator(const Emulator&) = delete;
    Emulator& operator=(const Emulator&) = delete;
    Emulator(Emulator&&) = delete;
    Emulator& operator=(Emulator&&) = delete;

    void LoadROM(const std::filesystem::path& path, const PixelLink::Core::LoadOptions& options = {});
    [[nodiscard]] bool RunFrame();
    [[nodiscard]] PixelLink::Core::IEmulatorCore& Core() noexcept { return *core_; }
    [[nodiscard]] const PixelLink::Core::IEmulatorCore& Core() const noexcept { return *core_; }
    [[nodiscard]] int ScreenWidth() const noexcept { return core_->Video().width; }
    [[nodiscard]] int ScreenHeight() const noexcept { return core_->Video().height; }
    [[nodiscard]] double FramesPerSecond() const noexcept { return core_->Info().framesPerSecond; }

    // Renderer is borrowed and must outlive this component or be detached.
    [[nodiscard]] bool SetRenderer(SDL_Renderer* renderer) noexcept;
    void ClearRenderer() noexcept;
    [[nodiscard]] bool Render(const SDL_FRect& destination) const noexcept;
    [[nodiscard]] bool InitializeAudio(const AudioConfig& config = {}) noexcept;
    void ShutdownAudio() noexcept;
    [[nodiscard]] bool PushAudio(std::span<const float> interleavedSamples) noexcept;
    void HandleEvent(const SDL_Event& event) noexcept;
    void ClearInput() noexcept;
    void SetInput(std::uint32_t port, const InputState& input) noexcept;
    [[nodiscard]] const InputState& Input() const noexcept { return inputState_; }
    [[nodiscard]] bool HasRenderer() const noexcept { return renderer_ != nullptr; }
    [[nodiscard]] bool IsAudioInitialized() const noexcept { return audioStream_ != nullptr; }
private:
    std::shared_ptr<const PixelLink::Core::CoreRegistry> registry_;
    std::unique_ptr<PixelLink::Core::IEmulatorCore> core_;
    SDL_Renderer* renderer_ = nullptr;
    SDL_Texture* texture_ = nullptr;
    SDL_AudioStream* audioStream_ = nullptr;
    int textureWidth_ = 0, textureHeight_ = 0;
    int audioChannels_ = 0, audioSampleRate_ = 0;
    InputState inputState_{};
    [[nodiscard]] bool UpdateVideoFromCore() noexcept;
    void SetKeyState(int scancode, bool pressed) noexcept;
};
} // namespace PixelLink::Frontend
