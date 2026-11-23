#include <algorithm>
#include <array>
#include <cctype>
#include <cmath>
#include <format>
#include <fstream>
#include <stdexcept>
#include <utility>

#include <PixelLink/Frontend/Application.hpp>
#include <PixelLink/Frontend/Layout.hpp>
#include <PixelLink/Runtime/BuiltInCores.hpp>

namespace fs = std::filesystem;
namespace PixelLink::Frontend {
namespace {
using namespace Layout;
constexpr SDL_Color MUTED{165, 168, 187, 255}, ACCENT{69, 247, 115, 255};
constexpr SDL_Color INK{244, 244, 247, 255}, BORDER{74, 77, 97, 255};
constexpr SDL_Color BASE{39, 41, 53, 255}, PANEL{51, 53, 68, 255}, DARK{31, 33, 44, 255};
constexpr SDL_Color PURPLE{189, 147, 249, 255}, CYAN{128, 228, 249, 255};
bool Contains(const SDL_FRect& r, float x, float y) { return x >= r.x && x < r.x+r.w && y >= r.y && y < r.y+r.h; }
void Fill(SDL_Renderer* renderer, const SDL_FRect& r, SDL_Color c) {
    SDL_SetRenderDrawColor(renderer, c.r,c.g,c.b,c.a); SDL_RenderFillRect(renderer,&r);
}
void Round(SDL_Renderer* renderer, SDL_FRect r, SDL_Color c, float radius = 6) {
    Fill(renderer,{r.x+radius,r.y,r.w-2*radius,r.h},c);
    Fill(renderer,{r.x,r.y+radius,r.w,r.h-2*radius},c);
    for (int y=0; y<static_cast<int>(radius); ++y) {
        float inset = radius - std::sqrt(radius*radius-(radius-y-0.5f)*(radius-y-0.5f));
        Fill(renderer,{r.x+inset,r.y+y,r.w-2*inset,1},c);
        Fill(renderer,{r.x+inset,r.y+r.h-y-1,r.w-2*inset,1},c);
    }
}
void Folder(SDL_Renderer* renderer, float x, float y, float scale=1) {
    Round(renderer,{x,y,12*scale,7*scale},{237,174,54,255},2*scale);
    Round(renderer,{x,y+4*scale,27*scale,19*scale},{247,195,83,255},2*scale);
    Fill(renderer,{x+2*scale,y+8*scale,23*scale,2*scale},{255,218,134,255});
}
void CartridgeIcon(SDL_Renderer* renderer, float x, float y, float scale=1) {
    Round(renderer,{x,y,54*scale,60*scale},CYAN,4*scale);
    Round(renderer,{x+scale,y+scale,52*scale,58*scale},BASE,4*scale);
    const std::array<SDL_Color,3> colors{ACCENT,PURPLE,SDL_Color{249,118,205,255}};
    for(int row=0;row<3;++row) for(int column=0;column<3;++column)
        Fill(renderer,{x+(7+column*15)*scale,y+(8+row*16)*scale,9*scale,8*scale},colors[row]);
}
std::string Lower(std::string s) { std::transform(s.begin(),s.end(),s.begin(),[](unsigned char c){ return static_cast<char>(std::tolower(c)); }); return s; }
std::string SizeLabel(std::uintmax_t n) { return n>=1024*1024 ? std::format("{:.1f} MB",n/(1024.0*1024)) : std::format("{} KB",(n+1023)/1024); }
void PopUTF8(std::string& s) { if(s.empty()) return; auto p=s.size()-1; while(p>0 && (static_cast<unsigned char>(s[p])&0xC0)==0x80) --p; s.erase(p); }
}

Application::Application(ApplicationOptions options)
    : options_(std::move(options)), library_(options_.romDirectory, options_.additionalRoots, options_.cores), directory_(library_.Root()) { if(!options_.cores) options_.cores=Runtime::BuiltInCores(); }
Application::~Application() {
    emulator_.reset(); text_.reset();
    if(renderer_) SDL_DestroyRenderer(renderer_);
    if(window_) SDL_DestroyWindow(window_);
    if(sdlInitialized_) SDL_Quit();
}
void Application::Initialize() {
    if(!SDL_Init(SDL_INIT_VIDEO|SDL_INIT_EVENTS)) throw std::runtime_error(SDL_GetError());
    sdlInitialized_=true; audioAvailable_=SDL_InitSubSystem(SDL_INIT_AUDIO);
    auto flags=SDL_WINDOW_RESIZABLE|SDL_WINDOW_HIGH_PIXEL_DENSITY|(options_.hidden?SDL_WINDOW_HIDDEN:0);
    if(!SDL_CreateWindowAndRenderer("PixelLink",options_.hidden?1920:1600,options_.hidden?1032:860,flags,&window_,&renderer_)) throw std::runtime_error(SDL_GetError());
    SDL_SetWindowMinimumSize(window_,1100,592);
    if(!SDL_SetRenderLogicalPresentation(renderer_,1920,1032,SDL_LOGICAL_PRESENTATION_LETTERBOX)) throw std::runtime_error(SDL_GetError());
    text_=std::make_unique<TextRenderer>(renderer_);
    std::error_code ec; fs::create_directories(directory_,ec);
    history_.push_back(directory_); addressText_=PathUTF8(directory_);
    Refresh();
    if(!audioAvailable_) SetStatus("音频设备不可用，游戏仍可运行",true);
}
void Application::SetStatus(std::string status,bool error) { status_=std::move(status); statusError_=error; }
void Application::Filter() {
    const auto oldPath = selected_<browser_.size()?browser_[selected_].path:fs::path{};
    browser_.clear();
    const auto query=Lower(search_);
    std::error_code ec;
    if(query.empty()) {
        fs::directory_iterator it(directory_,fs::directory_options::skip_permission_denied,ec), end;
        while(!ec && it!=end) {
            const auto path=it->path(); std::error_code itemError;
            const bool folder=it->is_directory(itemError);
            if(!itemError && !folder && it->is_regular_file(itemError) && library_.Registry().Supports(path)) {
                const auto size=folder?0:it->file_size(itemError);
                if(!itemError) browser_.push_back({path,PathUTF8(path.filename()),folder,size});
            }
            it.increment(ec);
        }
    } else {
        // Search the current folder and its indexed descendants without running cartridges.
        for(const auto& entry:library_.Entries()) {
            const auto rel=entry.path.lexically_relative(directory_);
            if(!rel.empty() && !rel.is_absolute() && *rel.begin()!=".." &&
                Lower(PathUTF8(rel)).find(query)!=std::string::npos)
                browser_.push_back({entry.path,PathUTF8(rel),false,entry.size});
        }
    }
    for(auto& entry:browser_) if(!entry.directory) {
        try { entry.info=library_.Registry().Inspect(entry.path); }
        catch(const std::exception& e) { entry.error=e.what(); }
    }
    std::sort(browser_.begin(),browser_.end(),[](const auto& a,const auto& b){ return a.directory!=b.directory?a.directory>b.directory:Lower(a.name)<Lower(b.name); });
    selected_=scroll_=0;
    for(std::size_t i=0;i<browser_.size();++i) if(browser_[i].path==oldPath) { selected_=i; break; }
    MoveSelection(0);
    if(ec) SetStatus("无法读取文件夹："+ec.message(),true);
}
void Application::UpdatePreview() {
    preview_={};
    if(selected_>=browser_.size() || browser_[selected_].directory) return;
    const auto& entry=browser_[selected_];
    preview_.title=entry.info.title; preview_.mapper=entry.info.mapper; preview_.hardware=entry.info.system;
    preview_.battery=entry.info.battery; preview_.ramSize=entry.info.ramBytes;
    preview_.error=entry.error; preview_.valid=entry.error.empty();
}
void Application::Refresh() {
    library_.Refresh();
    sidebarFolders_.clear(); sidebarPage_=0;
    std::error_code sidebarError;
    fs::directory_iterator sidebar(directory_,fs::directory_options::skip_permission_denied,sidebarError), end;
    while(!sidebarError && sidebar!=end) {
        std::error_code itemError;
        if(sidebar->is_directory(itemError)) sidebarFolders_.push_back(sidebar->path());
        sidebar.increment(sidebarError);
    }
    std::sort(sidebarFolders_.begin(),sidebarFolders_.end());
    SetStatus("正在刷新游戏库");
    Filter();
    if(!library_.Warnings().empty()) SetStatus("部分文件无法读取："+library_.Warnings().front(),true);
    else if(!statusError_) SetStatus(std::format("{} 个项目 · 游戏库共 {} 个 ROM",browser_.size(),library_.Entries().size()));
}
void Application::MoveSelection(int delta) {
    if(browser_.empty()) { selected_=scroll_=0; preview_={}; return; }
    selected_=static_cast<std::size_t>(std::clamp(static_cast<long long>(selected_)+delta,0LL,static_cast<long long>(browser_.size()-1)));
    if(selected_<scroll_) scroll_=selected_;
    if(selected_>=scroll_+ROWS) scroll_=selected_-ROWS+1;
    UpdatePreview();
}
bool Application::NavigateTo(const fs::path& path) {
    try {
        const auto target=fs::weakly_canonical(path.is_absolute()?path:directory_/path);
        if(!fs::is_directory(target)) throw std::runtime_error("地址不是可访问的文件夹");
        directory_=target; search_.clear(); selected_=scroll_=0;
        if(history_.empty() || history_[historyIndex_]!=target) {
            history_.resize(historyIndex_+1); history_.push_back(target); historyIndex_=history_.size()-1;
        }
        addressText_=PathUTF8(directory_); addressFocused_=searchFocused_=false; SDL_StopTextInput(window_);
        Refresh(); return true;
    } catch(const std::exception& e) { SetStatus("无法打开路径："+std::string(e.what()),true); return false; }
}
void Application::NavigateHistory(int delta) {
    const auto index=static_cast<long long>(historyIndex_)+delta;
    if(index<0 || index>=static_cast<long long>(history_.size())) return;
    std::error_code ec;
    if(!fs::is_directory(history_[index],ec)) { SetStatus("历史文件夹已不存在",true); return; }
    historyIndex_=static_cast<std::size_t>(index); directory_=history_[historyIndex_];
    addressText_=PathUTF8(directory_); search_.clear(); Refresh();
}
void Application::SelectTab(Tab tab) {
    if(pendingROM_) return;
    if(tab==activeTab_) return;
    if(emulator_) {
        emulator_->ClearInput();
        if(tab==Tab::Library) { resumeOnGameTab_=!paused_; if(!paused_) TogglePause(); }
        else if(resumeOnGameTab_ && paused_) { TogglePause(); resumeOnGameTab_=false; }
    }
    activeTab_=tab; searchFocused_=addressFocused_=false; SDL_StopTextInput(window_);
}
void Application::OpenSelection() {
    if(selected_>=browser_.size()) return;
    const auto entry=browser_[selected_];
    if(entry.directory) NavigateTo(entry.path); else OpenROM(entry.path);
}
bool Application::OpenROM(const fs::path& path) {
    if(pendingROM_) return false;
    try {
        (void)library_.Registry().Inspect(path);
        if(emulator_ && fs::weakly_canonical(path)==gamePath_) { SelectTab(Tab::Game); return true; }
        if(emulator_ && emulator_->Core().HasPersistentSave()) {
            pendingROM_=path; switchWasRunning_=!paused_;
            if(!paused_) TogglePause();
            emulator_->ClearInput(); SDL_StopTextInput(window_); searchFocused_=addressFocused_=false;
            SetStatus("当前游戏支持存档，请确认保存后切换"); return false;
        }
        return CommitROM(path);
    } catch(const std::exception& e) { SetStatus("无法启动游戏："+std::string(e.what()),true); return false; }
}
bool Application::ConfirmGameSwitch(bool saveAndSwitch) {
    if(!pendingROM_) return false;
    if(!saveAndSwitch) {
        pendingROM_.reset();
        if(switchWasRunning_ && emulator_ && paused_) TogglePause();
        SetStatus("已取消切换，当前游戏已保留"); return true;
    }
    const auto path=*pendingROM_;
    if(!CommitROM(path)) return false;
    pendingROM_.reset(); return true;
}
bool Application::CommitROM(const fs::path& path) {
    try {
        (void)library_.Registry().Inspect(path);
        auto localPath=fs::weakly_canonical(path);
        const auto relative=localPath.lexically_relative(fs::weakly_canonical(library_.Root()));
        if(relative.empty() || relative.is_absolute() || *relative.begin()=="..") {
            localPath=library_.Import(path);
            Filter();
        }
        if(emulator_ && !SaveGame()) return false;
        auto next=std::make_unique<Emulator>(options_.cores);
        next->LoadROM(localPath);
        if(!next->SetRenderer(renderer_)) throw std::runtime_error(SDL_GetError());
        const bool audio=audioAvailable_ && next->InitializeAudio();
        emulator_=std::move(next); gamePath_=localPath; gameName_=PathUTF8(localPath.stem());
        paused_=false; muted_=!audio; resumeOnGameTab_=false; activeTab_=Tab::Game;
        searchFocused_=addressFocused_=false; SDL_StopTextInput(window_);
        lastAutoSave_=SDL_GetTicks(); SDL_SetWindowTitle(window_,("PixelLink · "+gameName_).c_str());
        SetStatus(audio?"游戏已启动 · 退出前自动保存":"游戏已启动，但音频设备初始化失败",!audio);
        return true;
    } catch(const std::exception& e) { SetStatus("无法启动游戏："+std::string(e.what()),true); return false; }
}
bool Application::SaveGame() {
    if(!emulator_) return true;
    try {
        emulator_->Core().Save();
        SetStatus(emulator_->Core().HasPersistentSave()?"存档已保存 · 下次进入游戏会自动读取":"此 ROM 没有电池存档");
        lastAutoSave_=SDL_GetTicks(); return true;
    } catch(const std::exception& e) { SetStatus("保存失败，游戏仍保留："+std::string(e.what()),true); return false; }
}
bool Application::ExitGame() {
    if(!SaveGame()) return false;
    pendingROM_.reset(); emulator_.reset(); paused_=muted_=resumeOnGameTab_=false;
    activeTab_=Tab::Library; SDL_SetWindowTitle(window_,"PixelLink"); return true;
}
bool Application::ImportROM(const fs::path& path) {
    try {
        const auto imported=library_.Import(path);
        NavigateTo(library_.Root());
        for(std::size_t i=0;i<browser_.size();++i) if(fs::weakly_canonical(browser_[i].path)==imported) { selected_=i; break; }
        MoveSelection(0); SetStatus("已导入："+PathUTF8(imported.filename())); return true;
    } catch(const std::exception& e) { SetStatus("导入失败："+std::string(e.what()),true); return false; }
}

void SDLCALL Application::DialogCallback(void* userdata, const char* const* files, int) {
    std::unique_ptr<std::shared_ptr<DialogResult>> owner(static_cast<std::shared_ptr<DialogResult>*>(userdata));
    auto result = *owner;
    std::lock_guard guard(result->mutex);
    try {
        if (!files) {
            result->failed = true; result->error = SDL_GetError();
        } else {
            for (std::size_t i = 0; files[i]; ++i) result->files.push_back(UTF8Path(files[i]));
        }
    } catch (const std::exception& error) {
        result->failed = true; result->error = error.what();
    }
    result->done = true;
}

void Application::BeginImport() {
    if (dialog_) return;
    dialog_ = std::make_shared<DialogResult>();
    auto& extensions=dialog_->filterPattern;
    for(const auto& extension:library_.Registry().Extensions()) {
        if(!extensions.empty()) extensions+=';';
        extensions+=extension.substr(1);
    }
    dialog_->filter={"PixelLink ROM", extensions.c_str()};
    SDL_ShowOpenFileDialog(DialogCallback, new std::shared_ptr<DialogResult>(dialog_), window_,
                          &dialog_->filter, 1, nullptr, true);
    SetStatus("请选择要导入的 ROM · 支持一次选择多个文件");
}

void Application::ConsumeDialog() {
    if (!dialog_) return;
    auto result = dialog_;
    std::vector<std::filesystem::path> files;
    std::string error;
    bool failed = false;
    {
        std::lock_guard guard(result->mutex);
        if (!result->done) return;
        files = std::move(result->files);
        failed = result->failed; error = result->error;
    }
    dialog_.reset();
    if (failed) { SetStatus("文件选择失败：" + error, true); return; }
    if (files.empty()) { SetStatus("已取消导入"); return; }
    std::size_t successes = 0;
    std::string firstError;
    for (const auto& file : files) {
        if (ImportROM(file)) ++successes;
        else if (firstError.empty()) firstError = status_;
    }
    SetStatus(std::format("导入完成：{} 成功 / {} 失败", successes, files.size() - successes) +
        (firstError.empty() ? "" : " · " + firstError), successes != files.size());
}

void Application::TogglePause() {
    if (!emulator_) return;
    paused_ = !paused_;
    emulator_->ClearInput();
    // Dropping the old audio stream prevents stale sound on pause/resume.
    emulator_->ShutdownAudio();
    if (!paused_ && !muted_ && !emulator_->InitializeAudio()) {
        muted_ = true; SetStatus("声音恢复失败：" + std::string(SDL_GetError()), true);
    } else SetStatus(paused_ ? "游戏已暂停" : "游戏已继续");
}

void Application::ToggleMute() {
    if (!emulator_) return;
    if (!muted_) { muted_ = true; emulator_->ShutdownAudio(); SetStatus("已静音"); }
    else if (paused_ || emulator_->InitializeAudio()) { muted_ = false; SetStatus("声音已开启"); }
    else SetStatus("无法打开音频设备：" + std::string(SDL_GetError()), true);
}

void Application::LibraryClick(float x,float y,int clicks) {
    if(Contains(ADDRESS,x,y) || Contains(SEARCH,x,y)) {
        addressFocused_=Contains(ADDRESS,x,y); searchFocused_=!addressFocused_;
        if(addressFocused_) addressText_=PathUTF8(directory_);
        SDL_StartTextInput(window_); return;
    }
    addressFocused_=searchFocused_=false; SDL_StopTextInput(window_);
    if(Contains(UP,x,y)) NavigateTo(directory_.parent_path());
    else if(Contains(IMPORT,x,y)) BeginImport();
    else if(Contains(REFRESH,x,y)) Refresh();
    else if(Contains({38,213,245,47},x,y)) NavigateTo(library_.Root());
    else if(x>=48 && x<275 && y>=314 && y<390) {
        const auto index=sidebarPage_*2+static_cast<std::size_t>((y-314)/38);
        if(index<sidebarFolders_.size()) NavigateTo(sidebarFolders_[index]);
    }
    else if(Contains({225,282,24,28},x,y) && sidebarPage_>0) --sidebarPage_;
    else if(Contains({253,282,24,28},x,y) && (sidebarPage_+1)*2<sidebarFolders_.size()) ++sidebarPage_;
    else if(Contains(PLAY,x,y)) { if(selected_<browser_.size() && (browser_[selected_].directory || preview_.valid)) OpenSelection(); }
    else if(x>=LIST_LEFT && x<LIST_LEFT+LIST_WIDTH && y>=LIST_TOP && y<LIST_TOP+ROWS*ROW_HEIGHT) {
        const auto index=scroll_+static_cast<std::size_t>((y-LIST_TOP)/ROW_HEIGHT);
        if(index<browser_.size()) { selected_=index; UpdatePreview(); if(clicks>=2) OpenSelection(); }
    }
}
void Application::GameClick(float x,float y) {
    if(!emulator_) { if(Contains({560,640,330,58},x,y)) SelectTab(Tab::Library); return; }
    if(Contains(MUTE,x,y)) ToggleMute();
    else if(Contains(PAUSE,x,y)) TogglePause();
    else if(Contains(SAVE,x,y)) SaveGame();
    else if(Contains(BACK,x,y)) ExitGame();
    else if(Contains({1480,813,383,62},x,y)) SelectTab(Tab::Library);
}
void Application::HandleEvent(const SDL_Event& original) {
    const bool forwardInput=activeTab_==Tab::Game && InGame() && !pendingROM_;
    SDL_Event event=original; SDL_ConvertEventToRenderCoordinates(renderer_,&event);
    if(event.type==SDL_EVENT_QUIT || event.type==SDL_EVENT_WINDOW_CLOSE_REQUESTED) {
        if(!dialog_ && ExitGame()) running_=false;
        else if(dialog_) SetStatus("请先关闭文件选择窗口",true);
        return;
    }
    if(event.type==SDL_EVENT_WINDOW_FOCUS_LOST) {
        focused_=false; resumeOnGameTab_=false; switchWasRunning_=false;
        if(emulator_) { emulator_->ClearInput(); if(!paused_) TogglePause(); }
    }
    if(event.type==SDL_EVENT_WINDOW_FOCUS_GAINED) focused_=true;
    if(event.type==SDL_EVENT_MOUSE_MOTION) { mouseX_=event.motion.x; mouseY_=event.motion.y; }
    if(pendingROM_) {
        if(event.type==SDL_EVENT_MOUSE_BUTTON_DOWN && event.button.button==SDL_BUTTON_LEFT) {
            if(Contains(CANCEL_SWITCH,event.button.x,event.button.y)) ConfirmGameSwitch(false);
            else if(Contains(CONFIRM_SWITCH,event.button.x,event.button.y)) ConfirmGameSwitch(true);
        }
        if(event.type==SDL_EVENT_KEY_DOWN && !event.key.repeat) {
            if(event.key.scancode==SDL_SCANCODE_ESCAPE) ConfirmGameSwitch(false);
            else if(event.key.scancode==SDL_SCANCODE_RETURN) ConfirmGameSwitch(true);
        }
        return;
    }
    if(event.type==SDL_EVENT_DROP_FILE && event.drop.data && activeTab_==Tab::Library) ImportROM(UTF8Path(event.drop.data));
    if(event.type==SDL_EVENT_MOUSE_BUTTON_DOWN && event.button.button==SDL_BUTTON_LEFT) {
        const auto x=event.button.x,y=event.button.y;
        if(Contains(LIBRARY_TAB,x,y)) SelectTab(Tab::Library);
        else if(Contains(GAME_TAB,x,y)) SelectTab(Tab::Game);
        else if(activeTab_==Tab::Library) LibraryClick(x,y,event.button.clicks);
        else GameClick(x,y);
        return;
    }
    if(event.type==SDL_EVENT_MOUSE_WHEEL && activeTab_==Tab::Library) MoveSelection(-static_cast<int>(std::round(event.wheel.y))*3);
    if(event.type==SDL_EVENT_TEXT_INPUT && event.text.text && activeTab_==Tab::Library && (searchFocused_ || addressFocused_)) {
        auto& value=addressFocused_?addressText_:search_;
        if(value.size()+std::char_traits<char>::length(event.text.text)<=4096) value+=event.text.text;
        if(searchFocused_) Filter();
        return;
    }
    if(event.type==SDL_EVENT_KEY_DOWN && !event.key.repeat) {
        const auto key=event.key.scancode;
        const bool ctrl=(event.key.mod&SDL_KMOD_CTRL)!=0;
        if(ctrl && key==SDL_SCANCODE_TAB) { SelectTab(activeTab_==Tab::Library?Tab::Game:Tab::Library); return; }
        if(activeTab_==Tab::Game && emulator_) {
            if(key==SDL_SCANCODE_ESCAPE) { SelectTab(Tab::Library); return; }
            if(key==SDL_SCANCODE_F5) { SaveGame(); return; }
            if(key==SDL_SCANCODE_SPACE) { TogglePause(); return; }
            if(key==SDL_SCANCODE_M) { ToggleMute(); return; }
        } else if(activeTab_==Tab::Library) {
            if(ctrl && key==SDL_SCANCODE_L) { addressFocused_=true; searchFocused_=false; addressText_.clear(); SDL_StartTextInput(window_); return; }
            if(ctrl && key==SDL_SCANCODE_F) { searchFocused_=true; addressFocused_=false; SDL_StartTextInput(window_); return; }
            if(ctrl && key==SDL_SCANCODE_A && (searchFocused_ || addressFocused_)) { (addressFocused_?addressText_:search_).clear(); if(searchFocused_) Filter(); return; }
            if(ctrl && key==SDL_SCANCODE_O) BeginImport();
            else if(key==SDL_SCANCODE_F5) Refresh();
            else if(key==SDL_SCANCODE_RETURN) {
                if(addressFocused_) NavigateTo(UTF8Path(addressText_)); else OpenSelection();
            } else if(key==SDL_SCANCODE_ESCAPE) {
                search_.clear(); searchFocused_=addressFocused_=false; addressText_=PathUTF8(directory_); SDL_StopTextInput(window_); Filter();
            } else if(key==SDL_SCANCODE_BACKSPACE && (searchFocused_ || addressFocused_)) {
                PopUTF8(addressFocused_?addressText_:search_); if(searchFocused_) Filter();
            } else if(!addressFocused_ && !searchFocused_) {
                if(key==SDL_SCANCODE_UP) MoveSelection(-1);
                else if(key==SDL_SCANCODE_DOWN) MoveSelection(1);
                else if(key==SDL_SCANCODE_PAGEUP) MoveSelection(-static_cast<int>(ROWS));
                else if(key==SDL_SCANCODE_PAGEDOWN) MoveSelection(static_cast<int>(ROWS));
                else if(key==SDL_SCANCODE_BACKSPACE) NavigateTo(directory_.parent_path());
                else if((event.key.mod&SDL_KMOD_ALT) && key==SDL_SCANCODE_LEFT) NavigateHistory(-1);
                else if((event.key.mod&SDL_KMOD_ALT) && key==SDL_SCANCODE_RIGHT) NavigateHistory(1);
            }
            return;
        }
    }
    if(forwardInput && activeTab_==Tab::Game && emulator_ && !paused_ && focused_) emulator_->HandleEvent(event);
}
void Application::AdvanceFrame() {
    ConsumeDialog();
    if(emulator_ && !paused_ && activeTab_==Tab::Game && !pendingROM_) {
        try { if(!emulator_->RunFrame()) throw std::runtime_error(SDL_GetError()); }
        catch(const std::exception& e) { TogglePause(); SetStatus("游戏已暂停："+std::string(e.what()),true); }
    }
    if(emulator_ && SDL_GetTicks()-lastAutoSave_>=30'000) { SaveGame(); lastAutoSave_=SDL_GetTicks(); }
}
void Application::Label(const std::string& value,float x,float y,int size,SDL_Color color,float width) { text_->Draw(value,x,y,size,color,width); }
void Application::Button(const SDL_FRect& rect,const std::string& label,bool accent,bool enabled) {
    const bool hover=enabled && Contains(rect,mouseX_,mouseY_);
    Round(renderer_,rect,accent && enabled?(hover?SDL_Color{102,255,141,255}:ACCENT):BORDER,7);
    if(!accent || !enabled) Round(renderer_,{rect.x+1,rect.y+1,rect.w-2,rect.h-2},hover?SDL_Color{63,65,83,255}:DARK,6);
    Centered(label,rect,16,enabled?(accent?DARK:INK):MUTED);
}
void Application::Centered(const std::string& value,const SDL_FRect& rect,int size,SDL_Color color) {
    const auto width=text_->Width(value,size,rect.w-16);
    Label(value,rect.x+(rect.w-width)/2,rect.y+(rect.h-size-4)/2,size,color,rect.w-16);
}
void Application::DrawLibrary() {
    Round(renderer_,{24,78,1871,63},PANEL,10);
    Button(UP,"← 上一级");
    Button(REFRESH,"刷新  F5");
    Round(renderer_,ADDRESS,BORDER); Round(renderer_,{ADDRESS.x+1,ADDRESS.y+1,ADDRESS.w-2,ADDRESS.h-2},DARK);
    const auto relative=directory_.lexically_relative(library_.Root());
    const bool inLibrary=!relative.empty() && !relative.is_absolute() && *relative.begin()!="..";
    const auto location=relative=="."?"ROMs":inLibrary?"ROMs / "+PathUTF8(relative):PathUTF8(directory_);
    Label(addressFocused_?addressText_+"|":location,188,99,16,INK,1060);
    if(addressFocused_) Fill(renderer_,{ADDRESS.x+5,127,ADDRESS.w-10,2},PURPLE);
    Round(renderer_,SEARCH,BORDER); Round(renderer_,{SEARCH.x+1,SEARCH.y+1,SEARCH.w-2,SEARCH.h-2},DARK);
    Label(search_.empty()?"搜索游戏…  Ctrl+F":search_+(searchFocused_?"|":""),1302,99,16,search_.empty()?MUTED:INK,350);
    if(searchFocused_) Fill(renderer_,{SEARCH.x+5,127,SEARCH.w-10,2},PURPLE);

    Round(renderer_,{24,158,275,821},PANEL,10);
    Label("游戏库",48,181,15,MUTED);
    Round(renderer_,{38,213,245,47},PURPLE,7); Round(renderer_,{39,214,243,45},{64,58,83,255},6);
    Label("ROMs",60,227,16); Label(std::to_string(std::count_if(library_.Entries().begin(),library_.Entries().end(),[&](const auto& entry){ return entry.path.parent_path()==library_.Root(); })),246,229,13,PURPLE,32);
    Label("子目录",48,288,14,MUTED);
    if(sidebarFolders_.size()>2) {
        Button({225,282,24,28},"‹",false,sidebarPage_>0);
        Button({253,282,24,28},"›",false,(sidebarPage_+1)*2<sidebarFolders_.size());
    }
    for(std::size_t i=0;i<2 && sidebarPage_*2+i<sidebarFolders_.size();++i) {
        const auto y=314+static_cast<float>(i)*38;
        if(Contains({44,y,230,36},mouseX_,mouseY_)) Round(renderer_,{44,y,230,36},DARK);
        Label("-  "+PathUTF8(sidebarFolders_[sidebarPage_*2+i].filename()),64,y+10,14,MUTED,210);
    }
    Fill(renderer_,{48,401,227,1},BORDER);
    Label("导入游戏",48,427,14,MUTED);
    Button(IMPORT,dialog_?"选择中…":"＋ 导入 ROM…",false,!dialog_);
    Label("Alt+← / →  后退 / 前进",48,545,13,MUTED,225);
    Label("拖放文件以导入游戏",48,574,13,MUTED,225);

    Label("ROM 游戏库",326,173,26);
    Label(std::format("{} 个游戏 · 当前目录 {}",browser_.size(),relative=="."?"ROMs":PathUTF8(directory_.filename())),328,206,14,MUTED,1060);
    Round(renderer_,{326,234,1081,45},PANEL,7);
    Label("名称",350,250,14,MUTED); Label("类型",1006,250,14,MUTED);
    Label("大小",1168,250,14,MUTED); Label("存档",1280,250,14,MUTED);
    for(std::size_t row=0;row<ROWS;++row) {
        const auto index=scroll_+row; if(index>=browser_.size()) break;
        const auto& entry=browser_[index]; const float y=LIST_TOP+row*ROW_HEIGHT;
        const SDL_FRect rect{LIST_LEFT,y,LIST_WIDTH,ROW_HEIGHT};
        if(index==selected_) {
            Round(renderer_,rect,PURPLE,7);
            Round(renderer_,{rect.x+1,rect.y+1,rect.w-2,rect.h-2},{64,58,83,255},6);
        } else {
            Fill(renderer_,rect,Contains(rect,mouseX_,mouseY_)?SDL_Color{49,51,66,255}:SDL_Color{44,46,59,255});
            Fill(renderer_,{rect.x,rect.y+rect.h-1,rect.w,1},BORDER);
        }
        Label(entry.directory?"▸  "+entry.name:entry.name,350,y+31,16,INK,630);
        Label(entry.directory?"文件夹":entry.error.empty()?entry.info.mapper:"无法读取",1006,y+32,14,entry.directory?MUTED:CYAN,145);
        Label(entry.directory?"—":SizeLabel(entry.size),1168,y+32,14,MUTED,100);
        Label(entry.directory?"—":entry.info.battery?"电池":"无",1280,y+32,14,MUTED,108);
    }
    if(browser_.empty()) { Label(search_.empty()?"这个文件夹还没有 ROM":"没有匹配的 ROM",600,438,24,MUTED,660); Label("导入 ROM，或打开其他文件夹",650,482,16,MUTED,550); }
    if(browser_.size()>ROWS) {
        const float total=ROWS*ROW_HEIGHT, h=total*ROWS/browser_.size();
        Round(renderer_,{1412,LIST_TOP+(total-h)*scroll_/(browser_.size()-ROWS),4,h},MUTED,2);
    }

    Round(renderer_,{1430,158,465,821},PANEL,10);
    Label("游戏预览",1460,181,15,MUTED);
    const bool selected=selected_<browser_.size(), folder=selected && browser_[selected_].directory;
    Round(renderer_,{1460,220,405,221},{24,26,35,255},10);
    if(folder) Folder(renderer_,1600,295,4); else CartridgeIcon(renderer_,1594,255,2.5f);
    const auto title=folder?browser_[selected_].name:selected?(preview_.title.empty()?PathUTF8(browser_[selected_].path.stem()):preview_.title):"选择一款游戏";
    Label(title,1460,472,30,INK,405);
    Label(selected?browser_[selected_].name:"查看游戏信息，然后开始游玩",1460,507,16,MUTED,405);
    Round(renderer_,{1460,548,170,32},DARK,16); Round(renderer_,{1640,548,165,32},DARK,16);
    Label(folder?"文件夹":selected?preview_.hardware:"游戏预览",1475,555,13,CYAN,145);
    Label(folder?"目录":preview_.mapper,1655,555,13,PURPLE,140);
    Fill(renderer_,{1460,600,405,1},BORDER);
    Label("文件信息",1460,626,15,MUTED);
    auto detail=[&](const std::string& k,const std::string& v,float y) {
        Label(k,1460,y,14,MUTED,120);
        const auto width=text_->Width(v,14,235); Label(v,1865-width,y,14,INK,235);
    };
    if(selected && !folder) {
        detail("文件大小",SizeLabel(browser_[selected_].size),665);
        detail("存档支持",preview_.battery?"电池存档 · 自动保存":"无需电池存档",701);
        detail("ROM 文件",preview_.hardware,737);
        if(!preview_.valid) Label(preview_.error,1460,773,13,{255,120,140,255},405);
    } else if(folder) { detail("项目类型","文件夹",665); Label("双击打开，浏览其中的游戏",1460,709,15,MUTED,405); }
    Button(PLAY,folder?"打开文件夹":selected && emulator_ && browser_[selected_].path.lexically_normal()==gamePath_?"继续游玩":"开始游玩",true,selected && (folder || preview_.valid));
    if(selected && !folder && preview_.valid) {
        SDL_SetRenderDrawColor(renderer_,DARK.r,DARK.g,DARK.b,255);
        for(int i=0;i<16;++i) SDL_RenderLine(renderer_,1577,827+i,1591-std::abs(8-i)*1.7f,827+i);
    }
    Label("Enter",1805,825,14,DARK,50);
}
void Application::DrawGame() {
    Round(renderer_,{24,78,1871,57},PANEL,10);
    Label(emulator_?gameName_:"游戏",50,96,20,CYAN,1300);
    Label(emulator_?(paused_?"●  已暂停":"●  运行中"):"等待开始",1688,98,16,paused_?PURPLE:ACCENT,180);
    Round(renderer_,GAME_VIEW,BORDER,10);
    Round(renderer_,{25,151,1398,811},DARK,9);
    Round(renderer_,{1448,150,447,813},BORDER,10); Round(renderer_,{1449,151,445,811},PANEL,9);
    Label("操作说明",1480,160,22); Label("游戏按键与模拟器快捷操作",1480,194,15,MUTED,383);
    Fill(renderer_,{1480,224,383,1},BORDER);
    const std::array<std::pair<const char*,const char*>,9> keys{{{"移动","方向键"},{"A","Z"},{"B","X"},{"Start","Enter"},{"Select","Backspace"},{"暂停 / 继续","Space"},{"静音 / 取消静音","M"},{"保存","F5"},{"返回游戏库","Esc"}}};
    for(std::size_t i=0;i<keys.size();++i) {
        const float y=245+static_cast<float>(i)*71;
        const SDL_FRect row{1480,y,383,62};
        const bool hover=i>=5 && Contains(row,mouseX_,mouseY_);
        Round(renderer_,row,hover?SDL_Color{40,42,56,255}:DARK,9);
        Label(keys[i].first,1500,y+19,16,INK,190);
        Round(renderer_,{1706,y+12,139,38},BORDER,7); Round(renderer_,{1707,y+13,137,36},PANEL,6);
        Centered(keys[i].second,{1706,y+12,139,38},15,CYAN);
    }
    if(!emulator_) {
        CartridgeIcon(renderer_,654,337,2.5f);
        Label("还没有开始游戏",595,531,28); Label("在 ROM 游戏库中选择文件，点击开始游玩",506,579,18,MUTED,700);
        Button({560,640,330,58},"前往 ROM 游戏库",true); return;
    }
    Button(BACK,"保存并结束游戏");
    const float availableWidth=GAME_VIEW.w-54, availableHeight=GAME_VIEW.h-54;
    const float scale=std::min(availableWidth/emulator_->ScreenWidth(),availableHeight/emulator_->ScreenHeight());
    const float width=emulator_->ScreenWidth()*scale, height=emulator_->ScreenHeight()*scale;
    const SDL_FRect screen{GAME_VIEW.x+(GAME_VIEW.w-width)/2,GAME_VIEW.y+(GAME_VIEW.h-height)/2,width,height};
    if(!emulator_->Render(screen)) SetStatus("画面显示失败："+std::string(SDL_GetError()),true);
    if(paused_) {
        const float x=GAME_VIEW.x+GAME_VIEW.w/2-245, y=GAME_VIEW.y+GAME_VIEW.h/2-80;
        Round(renderer_,{x,y,490,160},{248,249,253,248},14);
        Centered("游戏已暂停",{x,y+25,490,45},32,DARK);
        Centered("空格继续 · ROM 标签页浏览游戏",{x,y+86,490,40},21,{105,111,128,255});
    }
}
void Application::DrawSwitchDialog() {
    SDL_SetRenderDrawBlendMode(renderer_,SDL_BLENDMODE_BLEND);
    Fill(renderer_,{0,0,WIDTH,HEIGHT},{10,11,17,190});
    Round(renderer_,{520,310,880,354},BORDER,14); Round(renderer_,{521,311,878,352},PANEL,13);
    Label("保存当前游戏并切换？",555,340,30);
    Label("当前游戏："+gameName_,555,405,18,INK,800);
    Label("即将启动："+PathUTF8(pendingROM_->stem()),555,450,18,INK,800);
    Label(statusError_?status_:"保存成功后，新游戏将替换当前运行的游戏。",555,520,16,statusError_?SDL_Color{255,120,140,255}:MUTED,800);
    Button(CANCEL_SWITCH,"取消"); Button(CONFIRM_SWITCH,"保存并切换",true);
    SDL_SetRenderDrawBlendMode(renderer_,SDL_BLENDMODE_NONE);
}
void Application::Draw() {
    SDL_SetRenderDrawColor(renderer_,BASE.r,BASE.g,BASE.b,255); SDL_RenderClear(renderer_); text_->BeginFrame();
    Fill(renderer_,{0,0,WIDTH,58},{35,37,48,255});
    Round(renderer_,LIBRARY_TAB,activeTab_==Tab::Library?BASE:PANEL,8);
    Round(renderer_,GAME_TAB,activeTab_==Tab::Game?BASE:PANEL,8);
    Label("ROM 游戏库",36,20,18,activeTab_==Tab::Library?INK:MUTED,180);
    Label("游戏",246,20,18,activeTab_==Tab::Game?INK:MUTED,100);
    Fill(renderer_,{0,57,WIDTH,1},BORDER);
    if(activeTab_==Tab::Library) DrawLibrary(); else DrawGame();
    Fill(renderer_,{0,996,WIDTH,36},DARK);
    Label(statusError_?"提示":"就绪",28,1007,13,statusError_?SDL_Color{255,120,140,255}:ACCENT,55);
    Label(status_,100,1007,13,statusError_?SDL_Color{255,145,160,255}:MUTED,1540);
    Label("Ctrl+Tab 切换标签页",1748,1007,13,MUTED,160);
    if(pendingROM_) DrawSwitchDialog();
    text_->EndFrame();
}
bool Application::SaveScreenshot(const std::filesystem::path& path) {
    auto* surface = SDL_RenderReadPixels(renderer_, nullptr);
    if (!surface) return false;
    const bool ok = path.extension() == ".png" ? SDL_SavePNG(surface, PathUTF8(path).c_str()) :
                                                SDL_SaveBMP(surface, PathUTF8(path).c_str());
    SDL_DestroySurface(surface);
    return ok;
}

bool Application::Present() {
    return SDL_RenderPresent(renderer_);
}

int Application::Run() {
    auto nextFrame = SDL_GetTicksNS();
    while (running_) {
        SDL_Event event;
        while (SDL_PollEvent(&event)) HandleEvent(event);
        if (!running_) break;
        AdvanceFrame(); Draw();
        if (!Present()) throw std::runtime_error(SDL_GetError());
        const auto frameNanoseconds=static_cast<Uint64>(1'000'000'000.0/(emulator_?emulator_->FramesPerSecond():60.0));
        nextFrame += frameNanoseconds;
        const auto now = SDL_GetTicksNS();
        if (now < nextFrame) SDL_DelayNS(nextFrame - now);
        else if (now - nextFrame > frameNanoseconds * 4) nextFrame = now;
    }
    return 0;
}
}
