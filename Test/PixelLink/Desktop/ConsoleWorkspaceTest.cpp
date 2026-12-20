#include <algorithm>
#include <filesystem>
#include <vector>

#include <PixelLink/GameBoy/GameBoyCore.hpp>
#include <PixelLink/NES/NESCore.hpp>
#include <PixelLink/Test/TestFramework.hpp>
#include <PixelLink/Test/TestSuites.hpp>
#include <PixelLink/TestUtils/Desktop.hpp>
#include <PixelLink/TestUtils/NES.hpp>

namespace fs = std::filesystem;
using namespace PixelLink::Frontend;
using namespace PixelLink::Test::Desktop::TestUtils;

namespace PixelLink::Test::Desktop::ConsoleWorkspaceTest {
namespace {
namespace TestNES = ::PixelLink::TestUtils::NES;

ApplicationOptions Options(const fs::path& root, Console initial=Console::GameBoy) {
    ApplicationOptions options{root / "gameboy", {}, true};
    options.nesDirectory=root / "nes"; options.initialConsole=initial; return options;
}
void Advance(Application& app, unsigned frames=10) {
    for(unsigned frame=0;frame<frames;++frame) app.AdvanceFrame();
    CHECK(!app.Paused());
}
void Click(Application& app,float x,float y) {
    SDL_Event click{}; click.type=SDL_EVENT_MOUSE_BUTTON_DOWN; click.button.button=SDL_BUTTON_LEFT;
    click.button.clicks=1; click.button.x=x; click.button.y=y; app.HandleEvent(click);
}
void Focus(Application& app,SDL_EventType type) { SDL_Event event{}; event.type=type; app.HandleEvent(event); }

void testIndependentMachineAndNavigationState() {
    Fixture fixture("console-workspaces");
    const auto gbRoot=fixture.path/"gameboy", nesRoot=fixture.path/"nes";
    const auto gb=gbRoot/"sub/a.gb", nes=nesRoot/"demo.nes";
    MakeROM(gb,0x00); MakeROM(gbRoot/"sub/b.gb",0x00,0x73);
    TestNES::Write(nes,TestNES::MakeImage(23,false,true,3));
    fs::create_directories(nesRoot/"empty");
    Application app(Options(fixture.path)); ConfigureDrivers(); app.Initialize();
    CHECK(app.ActiveConsole()==Console::GameBoy && app.ActiveTab()==Application::Tab::Library);
    CHECK(app.NavigateTo(gb.parent_path())); CHECK(app.OpenROM(gb)); Advance(app);
    auto* gbEmulator=app.CurrentEmulator();
    auto& gbMachine=::PixelLink::GameBoy::GetMachine(gbEmulator->Core());
    gbMachine.GetBus().Write(0xC000,0x53);
    const auto pc=gbMachine.GetCPU().GetRegisterSnapshot().pc;
    Key(app,SDL_SCANCODE_Z); CHECK(gbEmulator->Input().a);
    Click(app,1770,28); // Use the visible FC/NES selector.
    CHECK(app.ActiveConsole()==Console::NES && !app.InGame());
    CHECK(app.ActiveTab()==Application::Tab::Library);
    CHECK(!gbEmulator->Input().a && !gbEmulator->IsAudioInitialized());
    CHECK(app.CurrentDirectory()==fs::weakly_canonical(nesRoot));
    CHECK(app.OpenROM(nes)); Advance(app);
    auto* nesEmulator=app.CurrentEmulator();
    auto& nesMachine=dynamic_cast<::PixelLink::NES::NESCore&>(nesEmulator->Core());
    CHECK(nesMachine.PeekMemory(0x20)==0x42);
    CHECK(app.SelectConsole(Console::GameBoy));
    CHECK(app.CurrentEmulator()==gbEmulator && !app.Paused());
    CHECK(app.ActiveTab()==Application::Tab::Game && app.CurrentDirectory()==fs::weakly_canonical(gb.parent_path()));
    CHECK(gbMachine.GetCPU().GetRegisterSnapshot().pc==pc && gbMachine.GetBus().Read(0xC000)==0x53);
    CHECK(gbEmulator->IsAudioInitialized() && !nesEmulator->IsAudioInitialized());

    Key(app,SDL_SCANCODE_M); CHECK(app.Muted());
    app.SelectTab(Application::Tab::Library); CHECK(app.Paused());
    CHECK(app.SelectConsole(Console::NES)); CHECK(app.CurrentEmulator()==nesEmulator && !app.Paused());
    CHECK(nesMachine.PeekMemory(0x20)==0x42);
    CHECK(app.SelectConsole(Console::GameBoy));
    CHECK(app.ActiveTab()==Application::Tab::Library && app.Paused() && app.Muted());
    app.SelectTab(Application::Tab::Game); CHECK(!app.Paused() && app.Muted() && !gbEmulator->IsAudioInitialized());

    Key(app,SDL_SCANCODE_SPACE); CHECK(app.Paused());
    CHECK(app.SelectConsole(Console::NES)); CHECK(app.SelectConsole(Console::GameBoy));
    CHECK(app.Paused()); // Manual pause never turns into an automatic resume.
    Key(app,SDL_SCANCODE_M); CHECK(!app.Muted());
    Key(app,SDL_SCANCODE_SPACE); CHECK(!app.Paused() && gbEmulator->IsAudioInitialized());
    CHECK(app.SelectConsole(Console::NES));
    Focus(app,SDL_EVENT_WINDOW_FOCUS_LOST);
    CHECK(app.Paused()); CHECK(app.SelectConsole(Console::GameBoy)); CHECK(app.Paused());
    Focus(app,SDL_EVENT_WINDOW_FOCUS_GAINED); CHECK(app.Paused());
    Key(app,SDL_SCANCODE_SPACE); CHECK(!app.Paused());

    // Each console owns a distinct navigation history and selected ROM.
    app.SelectTab(Application::Tab::Library); Key(app,SDL_SCANCODE_DOWN);
    CHECK(app.SelectConsole(Console::NES)); app.SelectTab(Application::Tab::Library);
    CHECK(app.NavigateTo(nesRoot/"empty"));
    CHECK(app.SelectConsole(Console::GameBoy));
    CHECK(app.CurrentDirectory()==fs::weakly_canonical(gb.parent_path()));
    Key(app,SDL_SCANCODE_RETURN);
    CHECK(app.CurrentEmulator()!=gbEmulator);
    CHECK(::PixelLink::GameBoy::GetMachine(app.CurrentEmulator()->Core()).GetCartridge().Read(0x156)==0x73);
    CHECK(app.SelectConsole(Console::NES));
    CHECK(app.CurrentDirectory()==fs::weakly_canonical(nesRoot/"empty"));
    CHECK(app.CurrentEmulator()==nesEmulator && app.ActiveTab()==Application::Tab::Library);
    app.Draw(); CHECK(app.SaveScreenshot(ArtifactRoot()/"console-workspaces.png")); CHECK(app.Present());
    SDL_Event quit{}; quit.type=SDL_EVENT_QUIT; app.HandleEvent(quit); CHECK(!app.Running());
}

void testLibraryIsolationAndPendingSwitch() {
    Fixture fixture("console-library-isolation");
    const auto gbRoot=fixture.path/"gameboy", nesRoot=fixture.path/"nes";
    const auto gb=gbRoot/"battery.gb", second=gbRoot/"second.gb", nes=nesRoot/"demo.nes";
    MakeROM(gb); MakeROM(second,0x00);
    TestNES::Write(nes,TestNES::MakeImage());
    TestNES::Write(gbRoot/"wrong-library.nes",TestNES::MakeImage());
    MakeROM(nesRoot/"wrong-library.gb",0x00);
    Application app(Options(fixture.path,Console::NES)); ConfigureDrivers(); app.Initialize();
    CHECK(app.ActiveConsole()==Console::NES && app.Library().Entries().size()==1);
    CHECK(app.BrowserEntries().size()==1 && app.BrowserEntries()[0].path==nes);
    CHECK(app.SelectConsole(Console::GameBoy)); CHECK(app.Library().Entries().size()==2);
    CHECK(app.ImportROM(gbRoot/"wrong-library.nes"));
    CHECK(app.ActiveConsole()==Console::NES && fs::is_regular_file(nesRoot/"wrong-library.nes"));
    CHECK(app.Library().Entries().size()==2); CHECK(app.OpenROM(nes)); Advance(app);
    auto* nesEmulator=app.CurrentEmulator();
    CHECK(app.OpenROM(gb)); CHECK(app.ActiveConsole()==Console::GameBoy && !app.SwitchPending()); Advance(app);
    auto* gbEmulator=app.CurrentEmulator();
    // Importing into a console that retains a running game must reveal its
    // library, pause that game and keep it available through the Game tab.
    const auto external=fixture.path/"external/imported.nes";
    TestNES::Write(external,TestNES::MakeImage(23,false,true,3));
    CHECK(app.ImportROM(external));
    CHECK(app.ActiveConsole()==Console::NES && app.ActiveTab()==Application::Tab::Library);
    CHECK(app.CurrentDirectory()==fs::weakly_canonical(nesRoot));
    CHECK(app.CurrentEmulator()==nesEmulator && app.Paused());
    CHECK(!nesEmulator->IsAudioInitialized());
    CHECK(std::any_of(app.BrowserEntries().begin(),app.BrowserEntries().end(),[&](const auto& entry) {
        return entry.path==fs::weakly_canonical(nesRoot/"imported.nes");
    }));
    app.SelectTab(Application::Tab::Game);
    CHECK(app.CurrentEmulator()==nesEmulator && !app.Paused() && nesEmulator->IsAudioInitialized());
    Advance(app,2);
    CHECK(app.SelectConsole(Console::GameBoy)); CHECK(app.CurrentEmulator()==gbEmulator);
    CHECK(!app.OpenROM(second)); CHECK(app.SwitchPending() && app.Paused());
    CHECK(!app.SelectConsole(Console::NES));
    CHECK(!app.OpenROM(nes)); CHECK(!app.ImportROM(nes));
    app.SelectTab(Application::Tab::Library);
    CHECK(app.ActiveConsole()==Console::GameBoy && app.ActiveTab()==Application::Tab::Game);
    CHECK(app.CurrentEmulator()==gbEmulator && app.SwitchPending());
    CHECK(app.ConfirmGameSwitch(false)); CHECK(!app.SwitchPending() && !app.Paused());
    CHECK(app.SelectConsole(Console::NES)); CHECK(app.CurrentEmulator()==nesEmulator);
    CHECK(app.SelectConsole(Console::GameBoy)); CHECK(app.CurrentEmulator()==gbEmulator);
    SDL_Event quit{}; quit.type=SDL_EVENT_QUIT; app.HandleEvent(quit); CHECK(!app.Running());
}

void testAllConsoleSavesBeforeApplicationClose() {
    Fixture fixture("console-close-failure");
    const auto gb=fixture.path/"gameboy/battery.gb", nes=fixture.path/"nes/battery.nes";
    MakeROM(gb); TestNES::Write(nes,TestNES::MakeImage(1,true));
    Application app(Options(fixture.path)); ConfigureDrivers(); app.Initialize();
    CHECK(app.OpenROM(gb)); Advance(app); auto* gbEmulator=app.CurrentEmulator();
    CHECK(app.OpenROM(nes)); Advance(app); auto* nesEmulator=app.CurrentEmulator();
    CHECK(app.SaveAllGames());
    auto gbSave=gb; gbSave.replace_extension(".sav"); auto nesSave=nes; nesSave.replace_extension(".sav");
    fs::remove(gbSave); fs::create_directory(gbSave);
    ::PixelLink::GameBoy::GetMachine(gbEmulator->Core()).GetCartridge().Write(0xA000,0x76);
    SDL_Event quit{}; quit.type=SDL_EVENT_QUIT; app.HandleEvent(quit);
    CHECK(app.Running() && app.CurrentEmulator()==nesEmulator);
    CHECK(app.SelectConsole(Console::GameBoy)); CHECK(app.CurrentEmulator()==gbEmulator);
    CHECK(app.SelectConsole(Console::NES)); CHECK(app.CurrentEmulator()==nesEmulator);
    fs::remove(gbSave);
    fs::remove(nesSave); fs::create_directory(nesSave);
    CHECK(app.SelectConsole(Console::GameBoy)); app.HandleEvent(quit);
    CHECK(app.Running() && app.CurrentEmulator()==gbEmulator);
    CHECK(app.SelectConsole(Console::NES)); CHECK(app.CurrentEmulator()==nesEmulator);
    fs::remove(nesSave); app.HandleEvent(quit);
    CHECK(!app.Running() && !app.InGame());
    CHECK(fs::file_size(gbSave)==8192 && fs::file_size(nesSave)==8192);
    CHECK(app.SelectConsole(Console::GameBoy)); CHECK(!app.InGame());
}
}

void run() {
    PixelLink::Test::run("SDL console workspaces / retained machines, audio, pause and navigation",testIndependentMachineAndNavigationState);
    PixelLink::Test::run("SDL console workspaces / format isolation, routing and pending switch guard",testLibraryIsolationAndPendingSwitch);
    PixelLink::Test::run("SDL console workspaces / failed close retains every console until all saves succeed",testAllConsoleSavesBeforeApplicationClose);
}
}
