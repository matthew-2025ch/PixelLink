#include <algorithm>
#include <filesystem>
#include <fstream>
#include <vector>

#include <PixelLink/NES/NESCore.hpp>
#include <PixelLink/Test/TestFramework.hpp>
#include <PixelLink/Test/TestSuites.hpp>
#include <PixelLink/TestUtils/Desktop.hpp>
#include <PixelLink/TestUtils/NES.hpp>

namespace fs = std::filesystem;
using namespace PixelLink::Frontend;
using namespace PixelLink::Test::Desktop::TestUtils;

namespace PixelLink::Test::Desktop::NESIntegrationTest {
namespace {
namespace TestNES = ::PixelLink::TestUtils::NES;

void Advance(Application& app, const unsigned frames) {
    for (unsigned frame = 0; frame < frames; ++frame) app.AdvanceFrame();
    CHECK(!app.Paused());
}

void testNESImportAndExistingFrontend() {
    Fixture fixture("nes-desktop");
    const auto root = fixture.path / "roms";
    const auto nesRoot = fixture.path / "nes";
    const auto source = fixture.path / UTF8Path("external/红白机演示.NES");
    const auto gbPath = root / "legacy.gb";
    TestNES::Write(source, TestNES::MakeImage(23, false, true, 3));
    MakeROM(gbPath, 0x00);

    ApplicationOptions options{root, {}, true}; options.nesDirectory=nesRoot;
    Application app(std::move(options)); // The real built-in registry, without injection.
    ConfigureDrivers(); app.Initialize();
    CHECK(app.Library().Entries().size() == 1);
    CHECK(app.ImportROM(source));
    const auto local = nesRoot / source.filename();
    CHECK(fs::is_regular_file(local));
    CHECK(app.ActiveConsole() == Console::NES);
    CHECK(app.Library().Entries().size() == 1);
    const auto entry = std::find_if(app.BrowserEntries().begin(), app.BrowserEntries().end(),
        [&](const auto& value) { return value.path == fs::weakly_canonical(local); });
    CHECK(entry != app.BrowserEntries().end());
    CHECK(entry->info.coreId == "nes" && entry->error.empty());
    CHECK(entry->info.mapper == "VRC2b (23)");
    CHECK(app.OpenROM(local));
    CHECK(app.ActiveTab() == Application::Tab::Game);
    auto* emulator = app.CurrentEmulator();
    CHECK(emulator->Core().Info().id == "nes");
    CHECK(emulator->ScreenWidth() == 256 && emulator->ScreenHeight() == 240);
    CHECK(emulator->FramesPerSecond() > 60 && emulator->FramesPerSecond() < 61);
    CHECK(emulator->IsAudioInitialized());
    auto& core = dynamic_cast<::PixelLink::NES::NESCore&>(emulator->Core());

    Key(app, SDL_SCANCODE_Z);
    CHECK(emulator->Input().a);
    Advance(app, 10);
    CHECK(core.PeekMemory(0x20) == 0x42);
    // The original ROM publishes completed controller reads at $14/$15.
    // The existing keyboard mapping controls port 0; port 1 stays released.
    CHECK(core.PeekMemory(0x14) == 1);
    CHECK(core.PeekMemory(0x15) == 0);
    Key(app, SDL_SCANCODE_Z, SDL_EVENT_KEY_UP);
    Advance(app, 2);
    CHECK(!emulator->Input().a && core.PeekMemory(0x14) == 0);
    app.Draw();
    CHECK(app.SaveScreenshot(ArtifactRoot() / "nes-game.png"));
    CHECK(app.Present());

    Key(app, SDL_SCANCODE_Z);
    Key(app, SDL_SCANCODE_SPACE);
    CHECK(app.Paused() && !emulator->Input().a);
    CHECK(!emulator->IsAudioInitialized());
    const auto frame = core.Video();
    const std::vector<std::uint32_t> pausedPixels(frame.pixels.begin(), frame.pixels.end());
    app.AdvanceFrame();
    CHECK(std::equal(pausedPixels.begin(), pausedPixels.end(), core.Video().pixels.begin()));
    Key(app, SDL_SCANCODE_SPACE);
    CHECK(!app.Paused() && emulator->IsAudioInitialized());
    Advance(app, 2);
    CHECK(core.PeekMemory(0x14) == 0);

    CHECK(app.OpenROM(gbPath)); // A console change retains the NES instance.
    CHECK(!app.SwitchPending());
    CHECK(app.CurrentEmulator()->Core().Info().id == "gb");
    CHECK(app.CurrentEmulator()->ScreenWidth() == 160 && app.CurrentEmulator()->ScreenHeight() == 144);
    CHECK(app.OpenROM(local));
    CHECK(!app.SwitchPending());
    CHECK(app.CurrentEmulator()->Core().Info().id == "nes");
    CHECK(app.CurrentEmulator() == emulator); // Switching consoles retains this machine.
    CHECK(dynamic_cast<::PixelLink::NES::NESCore&>(app.CurrentEmulator()->Core()).PeekMemory(0x20) == 0x42);
    CHECK(app.ExitGame());
    auto sourceSave = source; sourceSave.replace_extension(".sav");
    CHECK(!fs::exists(sourceSave));
}

void testNESFailedSavePreservesCurrentGame() {
    Fixture fixture("nes-desktop-save");
    const auto root = fixture.path / "roms";
    const auto nesRoot = fixture.path / "nes";
    const auto nesPath = nesRoot / "battery.nes";
    const auto nextPath = nesRoot / "second.nes";
    TestNES::Write(nesPath, TestNES::MakeImage(1, true));
    TestNES::Write(nextPath, TestNES::MakeImage());

    ApplicationOptions options{root, {}, true}; options.nesDirectory=nesRoot;
    Application app(std::move(options));
    ConfigureDrivers(); app.Initialize(); CHECK(app.OpenROM(nesPath));
    auto* current = app.CurrentEmulator();
    CHECK(current->Core().HasPersistentSave());
    Key(app, SDL_SCANCODE_Z); Advance(app, 10);
    CHECK(app.SaveGame());
    auto save = nesPath; save.replace_extension(".sav");
    CHECK(fs::file_size(save) == 8192);
    CHECK(std::ifstream(save, std::ios::binary).get() == 1);
    Key(app, SDL_SCANCODE_Z, SDL_EVENT_KEY_UP); Advance(app, 2);

    fs::remove(save); fs::create_directory(save);
    CHECK(!app.SaveGame());
    CHECK(app.CurrentEmulator() == current);
    CHECK(!app.OpenROM(nextPath));
    CHECK(app.SwitchPending() && app.Paused());
    CHECK(!app.ConfirmGameSwitch(true));
    CHECK(app.SwitchPending() && app.InGame());
    CHECK(app.CurrentEmulator() == current && current->Core().Info().id == "nes");
    fs::remove(save);
    CHECK(app.ConfirmGameSwitch(true));
    CHECK(!app.SwitchPending());
    CHECK(fs::file_size(save) == 8192);
    CHECK(app.CurrentEmulator()->Core().Info().id == "nes");
    CHECK(app.ExitGame());
}
}

void run() {
    PixelLink::Test::run("SDL application / real NES import, input, render, pause and GB switching", testNESImportAndExistingFrontend);
    PixelLink::Test::run("SDL application / NES save failure preserves the active core", testNESFailedSavePreservesCurrentGame);
}
}
