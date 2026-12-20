#pragma once

#include <array>
#include <memory>
#include <mutex>
#include <optional>
#include <utility>
#include <vector>

#include <PixelLink/Frontend/Emulator.hpp>
#include <PixelLink/Frontend/ROMLibrary.hpp>
#include <PixelLink/Frontend/TextRenderer.hpp>

#include <SDL3/SDL.h>

namespace PixelLink::Frontend {
enum class Console { GameBoy, NES };

struct ApplicationOptions {
    std::filesystem::path romDirectory; // Game Boy library; retained for existing hosts.
    std::vector<std::filesystem::path> additionalRoots;
    bool hidden = false;
    std::shared_ptr<const Core::CoreRegistry> cores;
    std::filesystem::path nesDirectory;
    Console initialConsole = Console::GameBoy;
};

class Application {
public:
    enum class Tab { Library, Game };
    struct BrowserEntry {
        std::filesystem::path path;
        std::string name;
        bool directory = false;
        std::uintmax_t size = 0;
        Core::ROMInfo info;
        std::string error;
    };
    explicit Application(ApplicationOptions options);
    ~Application();
    Application(const Application&) = delete;
    Application& operator=(const Application&) = delete;
    void Initialize();
    int Run();
    void HandleEvent(const SDL_Event& event);
    void Draw();
    [[nodiscard]] bool Present();
    void AdvanceFrame();
    // Each console keeps its game, library navigation and tab state. A pending
    // save-and-switch dialog must be resolved before changing workspaces.
    bool SelectConsole(Console console);
    [[nodiscard]] Console ActiveConsole() const noexcept { return activeConsole_; }
    bool OpenROM(const std::filesystem::path& path);
    bool ConfirmGameSwitch(bool saveAndSwitch);
    bool NavigateTo(const std::filesystem::path& directory);
    void SelectTab(Tab tab);
    [[nodiscard]] Tab ActiveTab() const noexcept { return State().activeTab; }
    [[nodiscard]] bool SwitchPending() const noexcept { return State().pendingROM.has_value(); }
    [[nodiscard]] const std::filesystem::path& CurrentDirectory() const noexcept { return State().directory; }
    [[nodiscard]] const std::vector<BrowserEntry>& BrowserEntries() const noexcept { return State().browser; }
    bool SaveGame();
    bool SaveAllGames();
    bool ExitGame();
    bool ImportROM(const std::filesystem::path& path);
    bool SaveScreenshot(const std::filesystem::path& path);
    [[nodiscard]] bool InGame() const noexcept { return State().emulator != nullptr; }
    [[nodiscard]] bool Paused() const noexcept { return State().paused; }
    [[nodiscard]] bool Muted() const noexcept { return State().muted; }
    [[nodiscard]] bool Running() const noexcept { return running_; }
    [[nodiscard]] const ROMLibrary& Library() const noexcept { return State().library; }
    [[nodiscard]] const std::string& Status() const noexcept { return State().status; }
    [[nodiscard]] Emulator* CurrentEmulator() noexcept { return State().emulator.get(); }
private:
    struct DialogResult {
        std::mutex mutex;
        bool done = false;
        bool failed = false;
        std::string error;
        std::vector<std::filesystem::path> files;
        std::string filterPattern;
        SDL_DialogFileFilter filter{};
    };
    struct Preview {
        bool valid = false;
        bool battery = false;
        std::string title, mapper, hardware, error;
        std::uintmax_t ramSize = 0;
    };
    struct Workspace {
        Workspace(std::filesystem::path root, std::vector<std::filesystem::path> additionalRoots,
                  std::shared_ptr<const Core::CoreRegistry> registry, std::vector<std::string> extensions)
            : library(std::move(root), std::move(additionalRoots), std::move(registry), std::move(extensions)),
              directory(library.Root()) {}
        ROMLibrary library;
        std::unique_ptr<Emulator> emulator;
        std::vector<BrowserEntry> browser;
        std::vector<std::filesystem::path> sidebarFolders;
        std::size_t sidebarPage = 0;
        std::filesystem::path directory;
        std::vector<std::filesystem::path> history;
        std::size_t historyIndex = 0;
        Tab activeTab = Tab::Library;
        bool resumeOnGameTab = false;
        bool resumeOnConsole = false;
        std::optional<std::filesystem::path> pendingROM;
        bool switchWasRunning = false;
        Preview preview;
        std::size_t selected = 0, scroll = 0;
        std::string search;
        std::string status = "选择游戏，或导入你的 ROM 文件";
        std::string gameName;
        std::filesystem::path gamePath;
        bool searchFocused = false, addressFocused = false;
        std::string addressText;
        bool paused = false, muted = false, statusError = false, saveFailed = false;
        std::uint64_t lastAutoSave = 0;
    };
    ApplicationOptions options_;
    std::array<std::unique_ptr<Workspace>, 2> workspaces_;
    Console activeConsole_ = Console::GameBoy;
    [[nodiscard]] Workspace& State() noexcept { return *workspaces_[static_cast<std::size_t>(activeConsole_)]; }
    [[nodiscard]] const Workspace& State() const noexcept { return *workspaces_[static_cast<std::size_t>(activeConsole_)]; }
    [[nodiscard]] bool AnyPendingSwitch() const noexcept;
    bool SaveWorkspace(Workspace& state, Console console);
    bool ExitAllGames();
    void UpdateWindowTitle();
    SDL_Window* window_ = nullptr;
    SDL_Renderer* renderer_ = nullptr;
    std::unique_ptr<TextRenderer> text_;
    std::shared_ptr<DialogResult> dialog_;
    bool running_ = true;
    bool sdlInitialized_ = false;
    bool audioAvailable_ = false;
    bool focused_ = true;
    float mouseX_ = -1, mouseY_ = -1;
    void Filter();
    void Refresh();
    void UpdatePreview();
    void OpenSelection();
    bool CommitROM(const std::filesystem::path& path);
    void NavigateHistory(int delta);
    void MoveSelection(int delta);
    void BeginImport();
    void ConsumeDialog();
    static void SDLCALL DialogCallback(void* userdata, const char* const* files, int filter);
    void LibraryClick(float x, float y, int clicks);
    void GameClick(float x, float y);
    void TogglePause();
    void ToggleMute();
    void DrawLibrary();
    void DrawGame();
    void DrawSwitchDialog();
    void Label(const std::string& value, float x, float y, int size = 16,
               SDL_Color color = {244, 244, 247, 255}, float width = 1000);
    void Button(const SDL_FRect& rect, const std::string& label, bool accent = false, bool enabled = true);
    void Centered(const std::string& value, const SDL_FRect& rect, int size, SDL_Color color);
    void SetStatus(std::string status, bool error = false);
};
}
