#pragma once

#include <memory>
#include <string_view>
#include <vector>

#include <PixelLink/Core/EmulatorCore.hpp>

namespace PixelLink::Core {

// Construct/register once, then share as const between the library and players.
class CoreRegistry {
public:
    void Register(std::shared_ptr<const ICoreFactory> factory);
    [[nodiscard]] bool Supports(const std::filesystem::path& path) const;
    [[nodiscard]] ROMInfo Inspect(const std::filesystem::path& path) const;
    [[nodiscard]] std::unique_ptr<IEmulatorCore> Create(std::string_view id) const;
    [[nodiscard]] std::unique_ptr<IEmulatorCore> CreateDefault() const;
    [[nodiscard]] std::vector<std::string> Extensions() const;
private:
    std::vector<std::shared_ptr<const ICoreFactory>> factories_;
};

} // namespace PixelLink::Core
