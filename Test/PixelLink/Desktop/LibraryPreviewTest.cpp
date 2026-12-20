#include <PixelLink/Test/TestFramework.hpp>
#include <PixelLink/Test/TestSuites.hpp>
#include <PixelLink/TestUtils/Desktop.hpp>

namespace fs = std::filesystem;
using namespace PixelLink::Frontend;
using namespace PixelLink::Test::Desktop::TestUtils;

namespace PixelLink::Test::Desktop::LibraryPreviewTest {
namespace {

void testProjectLibraryPreview() {
    const auto project = fs::path(PIXELLINK_PROJECT_DIR);
    Application app({project / "assests/gameboy", {}, true});
    ConfigureDrivers();
    app.Initialize();
    CHECK(app.Library().Entries().size() >= 52); // 40 Mooneye + 12 APU tests.
    for (std::size_t i = 0; i < app.BrowserEntries().size(); ++i) {
        if (app.BrowserEntries()[i].name == "TicTacToe.gb") {
            for (std::size_t step = 0; step < i; ++step) Key(app, SDL_SCANCODE_DOWN);
            break;
        }
    }
    app.Draw();
    CHECK(app.SaveScreenshot(ArtifactRoot() / "project-library.png"));
    CHECK(app.Present());
    PixelLink::Utils::GetLogger().info("SDL video driver: {}", SDL_GetCurrentVideoDriver());
}

void testConceptGamePreview() {
    Fixture fixture("concept-game-preview");
    const auto copy=fixture.path / "TicTacToe.gb";
    fs::copy_file(fs::path(PIXELLINK_PROJECT_DIR) / "assests/gameboy/TicTacToe.gb",copy);
    Application app({fixture.path,{},true});
    ConfigureDrivers(); app.Initialize(); CHECK(app.OpenROM(copy));
    for(int frame=0;frame<180;++frame) app.AdvanceFrame();
    Key(app,SDL_SCANCODE_SPACE); CHECK(app.Paused());
    app.Draw(); CHECK(app.SaveScreenshot(ArtifactRoot() / "concept-game-paused.png")); CHECK(app.Present());
    CHECK(app.ExitGame());
}

} // namespace

void run() {
    PixelLink::Test::run("SDL application / actual project library preview", testProjectLibraryPreview);
    PixelLink::Test::run("SDL application / concept game and pause overlay", testConceptGamePreview);
}

} // namespace PixelLink::Test::Desktop::LibraryPreviewTest
