#pragma once

#include <PixelLink/Core/CoreRegistry.hpp>

namespace PixelLink::Runtime {
// The composition root is the only layer that chooses concrete console cores.
[[nodiscard]] std::shared_ptr<const Core::CoreRegistry> BuiltInCores();
}
