#include <fstream>

#include <PixelLink/GameBoy/GameBoyCore.hpp>
#include <PixelLink/Test/TestFramework.hpp>
#include <PixelLink/TestUtils/Desktop.hpp>
#include <PixelLink/TestUtils/TestCore.hpp>

namespace PixelLink::Test::Desktop {
void RunCoreReuseTests() {
    Test::run("SDL frontend / injected second console, variable video and independent ports", [] {
        using namespace Frontend;
        using namespace TestUtils;
        Fixture fixture("core-reuse");
        auto registry = std::make_shared<Core::CoreRegistry>();
        registry->Register(std::make_shared<PixelLink::GameBoy::GameBoyCoreFactory>());
        registry->Register(std::make_shared<PixelLink::TestUtils::TestCoreFactory>());
        const auto source = fixture.path / "external.NES", root = fixture.path / "library";
        { std::ofstream file(source); file << "FAKENES"; }
        { std::ofstream file(fixture.path / "external.state"); file << "existing-save"; }
        ApplicationOptions options{root, {}, true, registry};
        options.nesDirectory=fixture.path / "nes";
        Application app(std::move(options));
        ConfigureDrivers(); app.Initialize();
        CHECK(app.ImportROM(source));
        CHECK(app.ActiveConsole() == Console::NES);
        CHECK(app.Library().Entries().size() == 1);
        CHECK(std::filesystem::exists(fixture.path / "nes/external.state"));
        CHECK(app.OpenROM(fixture.path / "nes/external.NES"));
        auto& emulator = *app.CurrentEmulator();
        auto& core = dynamic_cast<PixelLink::TestUtils::TestCore&>(emulator.Core());
        CHECK(emulator.FramesPerSecond() == 50.0); CHECK(emulator.ScreenWidth() == 256 && emulator.ScreenHeight() == 240);
        Key(app, SDL_SCANCODE_Z); CHECK(core.inputs[0].a && !core.inputs[1].a);
        Core::InputState input; input.b = true; emulator.SetInput(1, input);
        CHECK(core.inputs[1].b && !core.inputs[0].b);
        app.AdvanceFrame(); CHECK(emulator.ScreenWidth() == 320);
        app.Draw(); CHECK(app.SaveScreenshot(ArtifactRoot() / "second-core.png")); CHECK(app.Present());
        app.AdvanceFrame(); CHECK(emulator.ScreenWidth() == 256);
        app.Draw(); CHECK(app.Present());
        Key(app, SDL_SCANCODE_SPACE); CHECK(!core.inputs[0].a && !core.inputs[1].b);
        CHECK(app.SaveGame()); CHECK(core.saves > 0);
        CHECK(app.ExitGame());
    });
}
}
