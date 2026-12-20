#include <algorithm>
#include <chrono>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <functional>
#include <set>
#include <string>

#include <PixelLink/NES/NESCore.hpp>
#include <PixelLink/NES/ROM.hpp>
#include <PixelLink/Runtime/BuiltInCores.hpp>
#include <PixelLink/Test/TestFramework.hpp>
#include <PixelLink/Test/TestRunner.hpp>
#include <PixelLink/TestUtils/NES.hpp>

namespace {
namespace fs=std::filesystem;
using PixelLink::NES::NESCore;
using PixelLink::NES::InspectROM;
using namespace PixelLink::TestUtils::NES;
struct Fixture {
    fs::path path=fs::path(PIXELLINK_NES_TEST_DIR)/("fixture-"+std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    Fixture(){ fs::create_directories(path); }
    ~Fixture(){ std::error_code ec; fs::remove_all(path,ec); }
};
void Reject(const std::function<void()>& action) { bool rejected=false; try{action();}catch(const std::exception&){rejected=true;} CHECK(rejected); }
void HeaderValidation() {
    Fixture fixture; const auto path=fixture.path/"image.nes";
    for(const unsigned mapper : {0u,1u,2u,3u,4u,7u,23u}) {
        Write(path,MakeImage(mapper)); CHECK(InspectROM(path).mapper==mapper);
        CHECK(PixelLink::NES::NESCoreFactory{}.Inspect(path).coreId=="nes");
    }
    Write(path,MakeImage(23,false,true,3)); CHECK(InspectROM(path).submapper==3);
    Write(path,MakeImage(0,false,true,0,false,1)); CHECK(InspectROM(path).FramesPerSecond()>49 && InspectROM(path).FramesPerSecond()<51);
    auto image=MakeImage(); image.resize(15); Write(path,image); Reject([&]{(void)InspectROM(path);});
    image=MakeImage(); image[0]='X'; Write(path,image); Reject([&]{(void)InspectROM(path);});
    image=MakeImage(); image.pop_back(); Write(path,image); Reject([&]{(void)InspectROM(path);});
    image=MakeImage(99); Write(path,image); Reject([&]{(void)InspectROM(path);});
    image=MakeImage(0,false,true); image[9]=15; Write(path,image); Reject([&]{(void)InspectROM(path);});
    image=MakeImage(0,false,true); image[10]=15; Write(path,image); Reject([&]{(void)InspectROM(path);});
    image=MakeImage(23,false,true,7); Write(path,image); Reject([&]{(void)InspectROM(path);});
    image=MakeImage(); image[7]|=1; Write(path,image); Reject([&]{(void)InspectROM(path);});
    image=MakeImage(1); image[4]=3; Write(path,image); Reject([&]{(void)InspectROM(path);});
    image=MakeImage(2); image[5]=3; image.resize(image.size()+16384); Write(path,image); Reject([&]{(void)InspectROM(path);});
    image=MakeImage(7); image[4]=1; Write(path,image); Reject([&]{(void)InspectROM(path);});
    image=MakeImage(); image[6]|=8; Write(path,image); Reject([&]{(void)InspectROM(path);});
    image=MakeImage(23,false,true,3); image[10]=7; Write(path,image); Reject([&]{(void)InspectROM(path);});
    CHECK(!fs::exists(fixture.path/"image.sav"));
}
void MachineVideoAudioAndPorts() {
    Fixture fixture; const auto path=fixture.path/"test.nes"; Write(path,MakeImage());
    const auto registry=PixelLink::Runtime::BuiltInCores(); CHECK(registry->Supports(path)); CHECK(registry->Inspect(path).coreId=="nes");
    auto generic=registry->Create("nes"); generic->LoadROM(path); auto& core=dynamic_cast<NESCore&>(*generic);
    CHECK(core.Info().inputPorts==2); CHECK(core.Video().width==256 && core.Video().height==240);
    CHECK(core.ConfigureAudio(48'000,true));
    PixelLink::Core::InputState first,second; first.a=true; first.right=true; second.b=true; second.start=true;
    core.SetInput(0,first); core.SetInput(1,second);
    bool signal=false; std::size_t sampleCount=0;
    for(unsigned frame=0;frame<70;++frame) {
        core.RunFrame(); const auto samples=core.TakeAudio();
        CHECK(samples.size()%2==0);
        for(std::size_t i=0;i<samples.size();i+=2) { CHECK(std::isfinite(samples[i]) && std::abs(samples[i])<=1); CHECK(samples[i]==samples[i+1]); signal|=std::abs(samples[i])>0.001f; }
        if(frame>=10) sampleCount+=samples.size()/2;
    }
    CHECK(core.PeekMemory(0x20)==0x42); CHECK(core.PeekMemory(0x14)==0x81); CHECK(core.PeekMemory(0x15)==0x0A);
    CHECK(signal); CHECK(sampleCount>47'000 && sampleCount<49'000);
    const auto video=core.Video(); std::set<std::uint32_t> colors(video.pixels.begin(),video.pixels.end()); CHECK(colors.size()>=2);
    for(const auto pixel:video.pixels) CHECK((pixel>>24)==255);
    CHECK(!core.HasPersistentSave());
    core.SetInput(0,{}); core.RunFrame(); CHECK(core.PeekMemory(0x14)==0); CHECK(core.PeekMemory(0x15)==0x0A);
    CHECK(core.ConfigureAudio(24'000,true)); core.RunFrame(); CHECK(core.TakeAudio().size()>600);
    CHECK(!core.ConfigureAudio(0,true)); CHECK(!core.ConfigureAudio(192001,true));
    CHECK(core.ConfigureAudio(48'000,false)); core.RunFrame(); CHECK(core.TakeAudio().empty());
    Reject([&]{core.LoadROM(fixture.path/"missing.nes");}); core.RunFrame(); CHECK(core.PeekMemory(0x20)==0x42);
    core.LoadROM(path); CHECK(core.PeekMemory(0x20)==0); // fresh CPU/RAM/input state
    Write(fs::path(PIXELLINK_NES_TEST_DIR)/"PixelLink-NES-Demo.nes",MakeImage());
}
void ContraMapperExecution() {
    Fixture fixture;
    for(const auto mapper : {2u,23u}) for(const bool nes20 : {false,true}) {
        const auto path=fixture.path/("mapper-"+std::to_string(mapper)+".nes");
        Write(path,MakeImage(mapper,false,nes20,mapper==23 && nes20?3:0));
        NESCore core; core.LoadROM(path); for(unsigned frame=0;frame<10;++frame) core.RunFrame();
        CHECK(core.PeekMemory(0x20)==0x42); CHECK(core.PeekMemory(0x21)==0x42);
        if(mapper==23) CHECK(core.PeekMemory(0x22)==1);
        if(mapper==23 && nes20) {
            CHECK(core.PeekMemory(0x23)==1); CHECK(core.PeekMemory(0x24)==0);
            CHECK(core.PeekMemory(0x25)==0x61); CHECK(core.PeekMemory(0x26)==0x70);
        }
        std::set<std::uint32_t> colors(core.Video().pixels.begin(),core.Video().pixels.end()); CHECK(colors.size()>=2);
    }
}
void PersistentProfilesAndTrainer() {
    Fixture fixture; const auto path=fixture.path/"shared.nes";
    Write(path,MakeImage(1,true));
    std::vector<std::uint8_t> original(8192,0x55); Write(fixture.path/"shared.sav",original);
    const auto a=fixture.path/"player1", b=fixture.path/"player2";
    NESCore first,second; first.LoadROM(path,{a}); second.LoadROM(path,{b});
    CHECK(!fs::exists(a)); CHECK(!fs::exists(b));
    PixelLink::Core::InputState input; input.a=true; first.SetInput(0,input); input.a=false; input.b=true; second.SetInput(0,input);
    for(unsigned i=0;i<10;++i){first.RunFrame();second.RunFrame();}
    CHECK(first.HasPersistentSave()); first.Save(); second.Save();
    CHECK(fs::file_size(a/"shared.sav")==8192); CHECK(std::ifstream(a/"shared.sav",std::ios::binary).get()==1);
    CHECK(std::ifstream(b/"shared.sav",std::ios::binary).get()==2); CHECK(std::ifstream(fixture.path/"shared.sav",std::ios::binary).get()==0x55);
    first.LoadROM(path,{a}); for(unsigned i=0;i<8;++i) first.RunFrame(); CHECK(first.PeekMemory(0x13)==1);
    fs::remove(a/"shared.sav"); fs::create_directory(a/"shared.sav"); Reject([&]{first.Save();});
    first.RunFrame(); CHECK(first.PeekMemory(0x20)==0x42); fs::remove(a/"shared.sav"); first.Save();
    const auto trainer=fixture.path/"trainer.nes"; Write(trainer,MakeImage(0,false,false,0,true));
    NESCore trained; trained.LoadROM(trainer); CHECK(trained.PeekMemory(0x7000)==0x73);
    auto noRAM=MakeImage(0,false,true); noRAM[10]=0;
    const std::vector<std::uint8_t> probe{0xA9,0xA7,0x8D,0x00,0x60,0xAD,0x00,0x60,0x85,0x30,0x4C,0x0A,0xE0};
    std::copy(probe.begin(),probe.end(),noRAM.begin()+16+32768-8192);
    const auto noRAMPath=fixture.path/"no-ram.nes"; Write(noRAMPath,noRAM);
    NESCore absent; absent.LoadROM(noRAMPath); absent.RunFrame(); CHECK(absent.PeekMemory(0x30)==0x60);
}
std::string TestOutput(const NESCore& core) {
    std::string result;
    for(std::uint16_t address=0x6004;address<0x6800;++address) { const auto value=core.PeekMemory(address); if(!value)break; result+=static_cast<char>(value); }
    return result;
}
void AccuracyROM(const fs::path& path) {
    CHECK(fs::is_regular_file(path)); NESCore core; core.LoadROM(path);
    for(unsigned frame=0;frame<6000;++frame) {
        core.RunFrame();
        if(core.PeekMemory(0x6001)!=0xDE || core.PeekMemory(0x6002)!=0xB0 || core.PeekMemory(0x6003)!=0x61) continue;
        const auto status=core.PeekMemory(0x6000);
        if(status==0x80) continue;
        if(status!=0) throw std::runtime_error("NES test failed ("+std::to_string(status)+"): "+TestOutput(core));
        return;
    }
    throw std::runtime_error("NES accuracy ROM timed out: "+path.string()+" "+TestOutput(core));
}
}
int main(int argc,char* argv[]) {
    return PixelLink::Test::RunTestProgram("NESTest","FC/NES Core Tests",[&] {
        if(argc==3 && std::string(argv[1])=="--accuracy") {
            const fs::path root=argv[2];
            for(const auto* directory : {"instr_test-v5/rom_singles","instr_timing/rom_singles","ppu_vbl_nmi/rom_singles","apu_test/rom_singles"}) {
                std::vector<fs::path> roms;
                for(const auto& entry:fs::directory_iterator(root/directory)) if(entry.path().extension()==".nes") roms.push_back(entry.path());
                std::sort(roms.begin(),roms.end());
                CHECK(!roms.empty());
                for(const auto& rom:roms) PixelLink::Test::run("NES accuracy / "+rom.filename().string(),[&]{AccuracyROM(rom);});
            }
            return;
        }
        PixelLink::Test::run("NES / strict iNES and NES 2.0 inspection",HeaderValidation);
        PixelLink::Test::run("NES / CPU, PPU, APU and two independent controller ports",MachineVideoAudioAndPorts);
        PixelLink::Test::run("NES / Contra mapper 2 and VRC2b mapper 23 execution",ContraMapperExecution);
        PixelLink::Test::run("NES / isolated battery profiles, failure recovery and trainer",PersistentProfilesAndTrainer);
    });
}
