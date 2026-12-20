#include <filesystem>
#include <optional>
#include <stdexcept>
#include <string>

#include <PixelLink/Frontend/Application.hpp>
#include <PixelLink/Utils/ApplicationLog.hpp>
#include <PixelLink/Utils/Logger.hpp>

#include <SDL3/SDL_main.h>

int main(int argc, char* argv[]) {
    using namespace PixelLink::Frontend;
    std::optional<PixelLink::Utils::ApplicationLog> runLog;
    try {
        const auto project = std::filesystem::path(PIXELLINK_PROJECT_DIR);
        runLog.emplace(project / "log");
        ApplicationOptions options{project / "assests/gameboy", {}};
        options.nesDirectory = project / "assests/nes";
        std::filesystem::path initialROM;
        for (int i = 1; i < argc; ++i) {
            const std::string argument = argv[i];
            if ((argument == "--rom-dir" || argument == "--gb-rom-dir") && i + 1 < argc) {
                options.romDirectory = UTF8Path(argv[++i]); options.additionalRoots.clear();
            } else if (argument == "--nes-rom-dir" && i + 1 < argc) {
                options.nesDirectory = UTF8Path(argv[++i]);
            } else if (argument == "--console" && i + 1 < argc) {
                const std::string console = argv[++i];
                if (console == "gb" || console == "gameboy") options.initialConsole = Console::GameBoy;
                else if (console == "nes" || console == "fc") options.initialConsole = Console::NES;
                else throw std::runtime_error("--console must be gb or nes");
            } else if (argument == "--rom" && i + 1 < argc) initialROM = UTF8Path(argv[++i]);
            else throw std::runtime_error("Usage: PixelLink [--console gb|nes] [--gb-rom-dir DIRECTORY] [--nes-rom-dir DIRECTORY] [--rom FILE]");
        }
        PixelLink::Utils::GetLogger().info("Game Boy ROM directory: {}", PathUTF8(options.romDirectory));
        PixelLink::Utils::GetLogger().info("FC/NES ROM directory: {}", PathUTF8(options.nesDirectory));
        Application app(std::move(options));
        app.Initialize();
        if (!initialROM.empty()) app.OpenROM(initialROM);
        const int result = app.Run();
        runLog->SetExitCode(result);
        return result;
    } catch (const std::exception& error) {
        if (runLog) { runLog->SetExitCode(1); runLog->Fail(error.what()); }
        else PixelLink::Utils::GetLogger().error("Could not initialize PixelLink: {}", error.what());
        SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, "PixelLink", error.what(), nullptr);
        return 1;
    }
}
