#include <cmath>
#include <limits>
#include <stdexcept>
#include <vector>

#include <PixelLink/Frontend/Emulator.hpp>
#include <PixelLink/Runtime/BuiltInCores.hpp>

#include <SDL3/SDL.h>

namespace PixelLink::Frontend {
Emulator::Emulator(std::shared_ptr<const PixelLink::Core::CoreRegistry> registry)
    : registry_(registry ? std::move(registry) : Runtime::BuiltInCores()), core_(registry_->CreateDefault()) {}
Emulator::~Emulator() { ShutdownAudio(); ClearRenderer(); }

void Emulator::LoadROM(const std::filesystem::path& path, const PixelLink::Core::LoadOptions& options) {
    const auto info = registry_->Inspect(path);
    auto next = registry_->Create(info.coreId);
    next->LoadROM(path, options);
    if (!std::isfinite(next->Info().framesPerSecond) || next->Info().framesPerSecond <= 0)
        throw std::runtime_error("Core reported an invalid frame rate");
    const AudioConfig previous{audioSampleRate_, audioChannels_};
    const bool audio = IsAudioInitialized();
    ShutdownAudio(); core_ = std::move(next); ClearInput();
    if (renderer_ && !UpdateVideoFromCore()) throw std::runtime_error(SDL_GetError());
    if (audio && !InitializeAudio(previous)) throw std::runtime_error(SDL_GetError());
}

bool Emulator::RunFrame() {
    core_->RunFrame();
    auto samples = core_->TakeAudio();
    if (audioStream_ && !samples.empty()) {
        if (samples.size() % 2 != 0) return false;
        const int queued = SDL_GetAudioStreamQueued(audioStream_);
        if (queued < 0) return false;
        const int maxQueued = audioSampleRate_ * audioChannels_ * static_cast<int>(sizeof(float)) / 4;
        if (queued > maxQueued && !SDL_ClearAudioStream(audioStream_)) return false;
        if (audioChannels_ == 1) {
            const auto count = samples.size() / 2;
            for (std::size_t i = 0; i < count; ++i) samples[i] = (samples[i * 2] + samples[i * 2 + 1]) * 0.5f;
            samples.resize(count);
        }
        if (!PushAudio(samples)) return false;
    }
    return !renderer_ || UpdateVideoFromCore();
}

bool Emulator::SetRenderer(SDL_Renderer* renderer) noexcept {
    if (!renderer) return false;
    if (renderer_ != renderer) { ClearRenderer(); renderer_ = renderer; }
    if (UpdateVideoFromCore()) return true;
    ClearRenderer(); return false;
}
void Emulator::ClearRenderer() noexcept {
    if (texture_) SDL_DestroyTexture(texture_);
    texture_ = nullptr; renderer_ = nullptr; textureWidth_ = textureHeight_ = 0;
}
bool Emulator::Render(const SDL_FRect& destination) const noexcept {
    return renderer_ && texture_ && SDL_RenderTexture(renderer_, texture_, nullptr, &destination);
}
bool Emulator::UpdateVideoFromCore() noexcept {
    const auto frame = core_->Video();
    if (frame.width <= 0 || frame.height <= 0 || frame.width > 8192 || frame.height > 8192 ||
        frame.pixels.size() != static_cast<std::size_t>(frame.width) * frame.height)
        return SDL_SetError("Core reported an invalid framebuffer");
    if (!texture_ || textureWidth_ != frame.width || textureHeight_ != frame.height) {
        if (texture_) SDL_DestroyTexture(texture_);
        texture_ = SDL_CreateTexture(renderer_, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STREAMING, frame.width, frame.height);
        if (!texture_) return false;
        textureWidth_ = frame.width; textureHeight_ = frame.height;
        if (!SDL_SetTextureScaleMode(texture_, SDL_SCALEMODE_NEAREST)) return false;
    }
    return SDL_UpdateTexture(texture_, nullptr, frame.pixels.data(), frame.width * static_cast<int>(sizeof(std::uint32_t)));
}

bool Emulator::InitializeAudio(const AudioConfig& config) noexcept {
    if ((config.channels != 1 && config.channels != 2) || config.sampleRate < 8'000 || config.sampleRate > 192'000) return false;
    ShutdownAudio();
    if (!core_->ConfigureAudio(config.sampleRate, false)) return false;
    SDL_AudioSpec spec{}; spec.format = SDL_AUDIO_F32; spec.channels = config.channels; spec.freq = config.sampleRate;
    audioStream_ = SDL_OpenAudioDeviceStream(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, &spec, nullptr, nullptr);
    if (!audioStream_) return false;
    if (!SDL_ResumeAudioStreamDevice(audioStream_)) { ShutdownAudio(); return false; }
    audioChannels_ = config.channels; audioSampleRate_ = config.sampleRate;
    if (!core_->ConfigureAudio(config.sampleRate, true)) { ShutdownAudio(); return false; }
    return true;
}
void Emulator::ShutdownAudio() noexcept {
    (void)core_->ConfigureAudio(audioSampleRate_ > 0 ? audioSampleRate_ : 48'000, false);
    if (audioStream_) SDL_DestroyAudioStream(audioStream_);
    audioStream_ = nullptr; audioChannels_ = audioSampleRate_ = 0;
}
bool Emulator::PushAudio(const std::span<const float> samples) noexcept {
    if (!audioStream_ || audioChannels_ <= 0) return false;
    if (samples.empty()) return true;
    if (samples.size() % audioChannels_ != 0 || samples.size_bytes() > static_cast<std::size_t>(std::numeric_limits<int>::max())) return false;
    return SDL_PutAudioStreamData(audioStream_, samples.data(), static_cast<int>(samples.size_bytes()));
}
void Emulator::HandleEvent(const SDL_Event& event) noexcept {
    if (event.type == SDL_EVENT_WINDOW_FOCUS_LOST) ClearInput();
    else if (event.type == SDL_EVENT_KEY_DOWN || event.type == SDL_EVENT_KEY_UP)
        SetKeyState(static_cast<int>(event.key.scancode), event.type == SDL_EVENT_KEY_DOWN);
}
void Emulator::SetInput(const std::uint32_t port, const InputState& input) noexcept {
    if (port >= core_->Info().inputPorts) return;
    if (port == 0) inputState_ = input;
    core_->SetInput(port, input);
}
void Emulator::ClearInput() noexcept {
    inputState_ = {};
    for (std::uint32_t port = 0; port < core_->Info().inputPorts; ++port) core_->SetInput(port, {});
}
void Emulator::SetKeyState(const int scancode, const bool pressed) noexcept {
    switch (scancode) {
    case SDL_SCANCODE_Z: inputState_.a = pressed; break;
    case SDL_SCANCODE_X: inputState_.b = pressed; break;
    case SDL_SCANCODE_RETURN: inputState_.start = pressed; break;
    case SDL_SCANCODE_BACKSPACE: inputState_.select = pressed; break;
    case SDL_SCANCODE_UP: inputState_.up = pressed; break;
    case SDL_SCANCODE_DOWN: inputState_.down = pressed; break;
    case SDL_SCANCODE_LEFT: inputState_.left = pressed; break;
    case SDL_SCANCODE_RIGHT: inputState_.right = pressed; break;
    default: return;
    }
    core_->SetInput(0, inputState_);
}
} // namespace PixelLink::Frontend
