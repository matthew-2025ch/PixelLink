#include <PixelLink/GameBoy/GameBoyCore.hpp>
#include <PixelLink/NES/NESCore.hpp>
#include <PixelLink/Runtime/BuiltInCores.hpp>

namespace PixelLink::Runtime {
std::shared_ptr<const Core::CoreRegistry> BuiltInCores() {
    static const auto registry = [] {
        auto result = std::make_shared<Core::CoreRegistry>();
        result->Register(std::make_shared<GameBoy::GameBoyCoreFactory>());
        result->Register(std::make_shared<NES::NESCoreFactory>());
        return result;
    }();
    return registry;
}
}
