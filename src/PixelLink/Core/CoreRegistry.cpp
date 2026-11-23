#include <algorithm>
#include <cctype>
#include <stdexcept>

#include <PixelLink/Core/CoreRegistry.hpp>

namespace PixelLink::Core {
namespace {
std::string Extension(const std::filesystem::path& path) {
    auto value = path.extension().string();
    std::transform(value.begin(), value.end(), value.begin(),
        [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return value;
}
bool Matches(const ICoreFactory& factory, const std::string& extension) {
    const auto& extensions = factory.Info().extensions;
    return std::find(extensions.begin(), extensions.end(), extension) != extensions.end();
}
}

void CoreRegistry::Register(std::shared_ptr<const ICoreFactory> factory) {
    if (!factory || factory->Info().id.empty() || factory->Info().extensions.empty())
        throw std::invalid_argument("A core requires an ID and ROM extensions");
    const auto& info = factory->Info();
    if (std::any_of(factories_.begin(), factories_.end(), [&](const auto& other) { return other->Info().id == info.id; }))
        throw std::invalid_argument("Duplicate emulator core ID");
    for (const auto& extension : info.extensions) {
        if (extension.size() < 2 || Extension(std::filesystem::path("rom" + extension)) != extension)
            throw std::invalid_argument("Core extensions must be lowercase and start with a dot");
    }
    factories_.push_back(std::move(factory));
}

bool CoreRegistry::Supports(const std::filesystem::path& path) const {
    const auto extension = Extension(path);
    return std::any_of(factories_.begin(), factories_.end(), [&](const auto& factory) { return Matches(*factory, extension); });
}

ROMInfo CoreRegistry::Inspect(const std::filesystem::path& path) const {
    const auto extension = Extension(path);
    std::string error = "此 ROM 格式尚未安装对应的模拟器核心";
    // Ambiguous extensions (.bin/.rom) are probed by each matching factory.
    for (const auto& factory : factories_) {
        if (!Matches(*factory, extension)) continue;
        try {
            auto info = factory->Inspect(path);
            info.coreId = factory->Info().id;
            for (const auto& suffix : info.saveExtensions) {
                if (suffix.size() < 2 || suffix[0] != '.' || suffix.find_first_of("/\\:") != std::string::npos)
                    throw std::runtime_error("Invalid core save extension");
            }
            return info;
        } catch (const std::exception& e) { error = e.what(); }
    }
    throw std::runtime_error(error);
}

std::unique_ptr<IEmulatorCore> CoreRegistry::Create(const std::string_view id) const {
    for (const auto& factory : factories_) if (factory->Info().id == id) {
        auto core = factory->Create();
        if (!core || core->Info().id != id) throw std::runtime_error("Core factory returned an incompatible instance");
        return core;
    }
    throw std::runtime_error("Emulator core is not registered");
}

std::vector<std::string> CoreRegistry::Extensions() const {
    std::vector<std::string> result;
    for (const auto& factory : factories_)
        for (const auto& extension : factory->Info().extensions)
            if (std::find(result.begin(), result.end(), extension) == result.end()) result.push_back(extension);
    return result;
}
std::unique_ptr<IEmulatorCore> CoreRegistry::CreateDefault() const {
    if (factories_.empty()) throw std::runtime_error("No emulator cores are registered");
    return Create(factories_.front()->Info().id);
}
} // namespace PixelLink::Core
