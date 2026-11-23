#include <fstream>
#include <vector>

#include <PixelLink/GameBoy/GameBoyCore.hpp>
#include <PixelLink/Test/TestFramework.hpp>
#include <PixelLink/Test/TestSuites.hpp>
#include <PixelLink/TestUtils/Desktop.hpp>

namespace fs = std::filesystem;
using namespace PixelLink::Frontend;
using namespace PixelLink::Test::Desktop::TestUtils;

namespace PixelLink::Test::Desktop::ApplicationTest {
namespace {

void testWindowAndGameLifecycle() {
    Fixture fixture("desktop-fixture");
    const auto root = fixture.path / "roms";
    const auto rom = root / UTF8Path("子目录/演示游戏.gb");
    const auto second = root / "second.gb";
    MakeROM(rom); MakeROM(second, 0x00);
    Application app({root, {}, true});
    ConfigureDrivers();
    app.Initialize();
    CHECK(app.Library().Entries().size() == 2);
    app.Draw();
    CHECK(app.SaveScreenshot(ArtifactRoot() / "library.png"));
    CHECK(app.Present());
    // Search with SDL text events, select with Enter.
    SDL_Event click{};
    click.type = SDL_EVENT_MOUSE_BUTTON_DOWN; click.button.button = SDL_BUTTON_LEFT;
    click.button.x = 1400; click.button.y = 110; click.button.clicks = 1;
    app.HandleEvent(click);
    SDL_Event text{}; text.type = SDL_EVENT_TEXT_INPUT; text.text.text = "演示游戏";
    app.HandleEvent(text);
    Key(app, SDL_SCANCODE_RETURN);
    CHECK(app.InGame());
    CHECK(PixelLink::GameBoy::GetMachine(app.CurrentEmulator()->Core()).GetCPU().GetRegisterSnapshot().pc == 0x100);
    CHECK(app.CurrentEmulator()->IsAudioInitialized());
    CHECK(!app.CurrentEmulator()->Input().start); // Selecting a ROM isn't a game key press.
    for (int i = 0; i < 12; ++i) app.AdvanceFrame();
    CHECK(PixelLink::GameBoy::GetMachine(app.CurrentEmulator()->Core()).GetCartridge().Read(0xA000) == 0x5A);
    app.Draw();
    CHECK(app.SaveScreenshot(ArtifactRoot() / "game.png"));
    CHECK(app.Present());
    Key(app, SDL_SCANCODE_Z);
    CHECK(app.CurrentEmulator()->Input().a);
    Key(app, SDL_SCANCODE_Z, SDL_EVENT_KEY_UP);
    CHECK(!app.CurrentEmulator()->Input().a);
    Key(app, SDL_SCANCODE_SPACE);
    CHECK(app.Paused());
    CHECK(!app.CurrentEmulator()->IsAudioInitialized());
    const auto pc = PixelLink::GameBoy::GetMachine(app.CurrentEmulator()->Core()).GetCPU().GetRegisterSnapshot().pc;
    app.AdvanceFrame();
    CHECK(PixelLink::GameBoy::GetMachine(app.CurrentEmulator()->Core()).GetCPU().GetRegisterSnapshot().pc == pc);
    Key(app, SDL_SCANCODE_SPACE);
    CHECK(!app.Paused());
    CHECK(app.CurrentEmulator()->IsAudioInitialized());
    Key(app, SDL_SCANCODE_M);
    CHECK(!app.CurrentEmulator()->IsAudioInitialized());
    Key(app, SDL_SCANCODE_M);
    CHECK(app.CurrentEmulator()->IsAudioInitialized());
    Key(app, SDL_SCANCODE_F5);
    auto save = rom; save.replace_extension(".sav");
    CHECK(fs::file_size(save) == 8192);
    auto* current = app.CurrentEmulator();
    CHECK(!app.OpenROM(fixture.path / "missing.gb"));
    CHECK(app.CurrentEmulator() == current); // Failed open preserves running game.
    // Save failure must neither discard the core nor close the app.
    fs::remove(save);
    fs::create_directory(save); // A directory cannot be written as a save file.
    PixelLink::GameBoy::GetMachine(app.CurrentEmulator()->Core()).GetCartridge().Write(0xA000, 0x76);
    CHECK(!app.ExitGame());
    CHECK(app.CurrentEmulator() == current);
    SDL_Event quit{}; quit.type = SDL_EVENT_QUIT;
    app.HandleEvent(quit);
    CHECK(app.Running());
    fs::remove(save);
    CHECK(app.ExitGame());
    CHECK(!app.InGame());
    CHECK(app.OpenROM(rom));
    auto& cartridge = PixelLink::GameBoy::GetMachine(app.CurrentEmulator()->Core()).GetCartridge();
    cartridge.Write(0x0000, 0x0A);
    CHECK(cartridge.Read(0xA000) == 0x76); // Persisted state is automatically loaded.
    CHECK(!app.OpenROM(second));
    CHECK(app.SwitchPending());
    CHECK(app.ConfirmGameSwitch(true));
    CHECK(PixelLink::GameBoy::GetMachine(app.CurrentEmulator()->Core()).GetCPU().GetRegisterSnapshot().pc == 0x100);
    CHECK(PixelLink::GameBoy::GetMachine(app.CurrentEmulator()->Core()).GetBus().Read(0xC000) == 0);
    SDL_Event focus{}; focus.type = SDL_EVENT_WINDOW_FOCUS_LOST;
    app.HandleEvent(focus);
    CHECK(app.Paused());
    Key(app, SDL_SCANCODE_ESCAPE);
    CHECK(app.ActiveTab() == Application::Tab::Library);
    CHECK(app.InGame()); // Browsing retains the paused game in its tab.
    CHECK(app.ExitGame());
    CHECK(!app.InGame());
    CHECK(app.Library().Entries().size() == 2);
    CHECK(!fs::exists(root / rom.filename())); // Local subfolders are not flattened.
    // A sibling directory with a similar name is external, too. Run the copied
    // ROM and its existing save without writing anything back to the source.
    const auto external = fixture.path / UTF8Path("roms-other/外部游戏.gb");
    MakeROM(external);
    auto sourceSave = external; sourceSave.replace_extension(".sav");
    {
        std::ofstream output(sourceSave, std::ios::binary);
        const std::vector<char> bytes(8192, 0x37);
        output.write(bytes.data(), bytes.size());
    }
    CHECK(app.OpenROM(external));
    CHECK(fs::exists(root / external.filename()));
    CHECK(app.Library().Entries().size() == 3);
    PixelLink::GameBoy::GetMachine(app.CurrentEmulator()->Core()).GetCartridge().Write(0x0000, 0x0A);
    CHECK(PixelLink::GameBoy::GetMachine(app.CurrentEmulator()->Core()).GetCartridge().Read(0xA000) == 0x37);
    app.AdvanceFrame();
    CHECK(app.ExitGame());
    auto importedSave = root / external.filename(); importedSave.replace_extension(".sav");
    CHECK(std::ifstream(importedSave, std::ios::binary).get() == 0x5A);
    CHECK(std::ifstream(sourceSave, std::ios::binary).get() == 0x37);
    CHECK(app.OpenROM(external));
    CHECK(app.Library().Entries().size() == 3); // Reopening reuses the imported ROM/save.
    PixelLink::GameBoy::GetMachine(app.CurrentEmulator()->Core()).GetCartridge().Write(0x0000, 0x0A);
    CHECK(PixelLink::GameBoy::GetMachine(app.CurrentEmulator()->Core()).GetCartridge().Read(0xA000) == 0x5A);
    CHECK(app.ExitGame());
    CHECK(app.OpenROM(rom));
    app.AdvanceFrame();
    app.HandleEvent(quit);
    CHECK(!app.Running());
    CHECK(!app.InGame());
}

void testExplorerNavigationAndSafeSwitch() {
    Fixture fixture("explorer-fixture");
    const auto root = fixture.path / "roms";
    const auto rom = root / UTF8Path("文件夹/存档游戏.gb");
    const auto second = root / "second.gb";
    MakeROM(rom); MakeROM(second, 0x00);
    fs::create_directory(root / UTF8Path("空文件夹"));
    const auto invalid = root / "bad.gb";
    { std::ofstream output(invalid); output << "invalid"; }
    Application app({root, {}, true});
    ConfigureDrivers(); app.Initialize();
    CHECK(app.ActiveTab() == Application::Tab::Library);
    CHECK(app.BrowserEntries().size() == 2); // Subfolders are navigated from the sidebar.
    CHECK(!app.BrowserEntries()[0].directory);
    auto save = rom; save.replace_extension(".sav");
    CHECK(!fs::exists(save)); // Merely browsing and previewing never creates saves.
    CHECK(app.NavigateTo(rom.parent_path()));
    CHECK(app.BrowserEntries().size() == 1);
    CHECK(app.BrowserEntries()[0].path == rom);
    CHECK(!app.NavigateTo(fixture.path / "missing"));
    CHECK(app.CurrentDirectory() == fs::weakly_canonical(rom.parent_path()));
    CHECK(app.NavigateTo(root / UTF8Path("空文件夹")));
    CHECK(app.BrowserEntries().empty());
    CHECK(app.NavigateTo(rom.parent_path()));
    SDL_Event addressKey{}; addressKey.type=SDL_EVENT_KEY_DOWN;
    addressKey.key.scancode=SDL_SCANCODE_L; addressKey.key.mod=SDL_KMOD_CTRL;
    app.HandleEvent(addressKey);
    const auto address=PathUTF8(root);
    SDL_Event addressText{}; addressText.type=SDL_EVENT_TEXT_INPUT; addressText.text.text=address.c_str();
    app.HandleEvent(addressText);
    Key(app, SDL_SCANCODE_RETURN);
    CHECK(app.CurrentDirectory() == fs::weakly_canonical(root));
    auto click=[&](float x,float y) {
        SDL_Event event{}; event.type=SDL_EVENT_MOUSE_BUTTON_DOWN;
        event.button.button=SDL_BUTTON_LEFT; event.button.clicks=1;
        event.button.x=x; event.button.y=y; app.HandleEvent(event);
    };
    SDL_Event historyKey{}; historyKey.type=SDL_EVENT_KEY_DOWN;
    historyKey.key.scancode=SDL_SCANCODE_LEFT; historyKey.key.mod=SDL_KMOD_ALT;
    app.HandleEvent(historyKey); // Back to the previous folder.
    CHECK(app.CurrentDirectory() == fs::weakly_canonical(rom.parent_path()));
    historyKey.key.scancode=SDL_SCANCODE_RIGHT;
    app.HandleEvent(historyKey); // Forward to the library root.
    CHECK(app.CurrentDirectory() == fs::weakly_canonical(root));
    CHECK(app.NavigateTo(rom.parent_path()));
    app.Draw();
    CHECK(!fs::exists(save));
    click(1600,830); // Preview pane's Play button.
    CHECK(app.InGame());
    CHECK(app.ActiveTab() == Application::Tab::Game);
    for (int i=0; i<12; ++i) app.AdvanceFrame();
    Key(app, SDL_SCANCODE_Z);
    CHECK(app.CurrentEmulator()->Input().a);
    app.SelectTab(Application::Tab::Library);
    CHECK(app.Paused());
    CHECK(!app.CurrentEmulator()->Input().a);
    const auto pc = PixelLink::GameBoy::GetMachine(app.CurrentEmulator()->Core()).GetCPU().GetRegisterSnapshot().pc;
    app.AdvanceFrame();
    CHECK(PixelLink::GameBoy::GetMachine(app.CurrentEmulator()->Core()).GetCPU().GetRegisterSnapshot().pc == pc);
    app.SelectTab(Application::Tab::Game);
    CHECK(!app.Paused());
    app.SelectTab(Application::Tab::Library);
    CHECK(app.NavigateTo(root));
    auto* old = app.CurrentEmulator();
    CHECK(!app.OpenROM(invalid));
    CHECK(!app.SwitchPending());
    CHECK(app.CurrentEmulator() == old);
    CHECK(!app.OpenROM(second));
    CHECK(app.SwitchPending());
    app.Draw();
    CHECK(app.SaveScreenshot(ArtifactRoot() / "switch-confirmation.png"));
    CHECK(app.Present());
    click(1060,615); // Cancel in the confirmation dialog.
    CHECK(!app.SwitchPending());
    CHECK(app.CurrentEmulator() == old);
    // Block the save path; confirmation must not discard the running core.
    if (fs::exists(save)) fs::remove(save);
    fs::create_directory(save);
    CHECK(!app.OpenROM(second));
    Key(app, SDL_SCANCODE_RETURN); // Confirm cannot bypass a failed save.
    CHECK(app.SwitchPending());
    CHECK(app.CurrentEmulator() == old);
    CHECK(app.Paused());
    fs::remove(save);
    Key(app, SDL_SCANCODE_RETURN); // Retry after fixing the path.
    CHECK(fs::file_size(save) == 8192);
    CHECK(!app.SwitchPending());
    CHECK(app.ActiveTab() == Application::Tab::Game);
    CHECK(PixelLink::GameBoy::GetMachine(app.CurrentEmulator()->Core()).GetCPU().GetRegisterSnapshot().pc == 0x100);
    CHECK(PixelLink::GameBoy::GetMachine(app.CurrentEmulator()->Core()).GetBus().Read(0xC000) == 0);
    // A ROM-only game has no save confirmation; it is replaced directly.
    CHECK(app.OpenROM(rom));
    CHECK(!app.SwitchPending());
    CHECK(app.ExitGame());
}

} // namespace

void run() {
    PixelLink::Test::run("SDL explorer / folders, tabs and save-confirmed replacement", testExplorerNavigationAndSafeSwitch);
    PixelLink::Test::run("SDL application / input, audio, save failures and game lifecycle", testWindowAndGameLifecycle);
}

} // namespace PixelLink::Test::Desktop::ApplicationTest
