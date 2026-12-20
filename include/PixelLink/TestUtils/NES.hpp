#pragma once

#include <algorithm>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <map>
#include <stdexcept>
#include <string>
#include <vector>

namespace PixelLink::TestUtils::NES {
// Original PixelLink test program: no commercial game code/data. It boots a
// real 6502, renders a tiled PPU pattern, plays CH1 and polls both controllers.
struct Assembler {
    std::vector<std::uint8_t> code;
    std::map<std::string, std::size_t> labels;
    struct Fixup { std::size_t offset; std::string label; bool relative; };
    std::vector<Fixup> fixups;
    void Emit(std::initializer_list<std::uint8_t> bytes) { code.insert(code.end(), bytes); }
    void Label(const std::string& name) { labels[name] = code.size(); }
    void Branch(std::uint8_t opcode, const std::string& label) { Emit({opcode,0}); fixups.push_back({code.size()-1,label,true}); }
    void Jump(const std::string& label) { Emit({0x4C,0,0}); fixups.push_back({code.size()-2,label,false}); }
    void Store(std::uint16_t address, std::uint8_t value) { Emit({0xA9,value,0x8D,static_cast<std::uint8_t>(address),static_cast<std::uint8_t>(address>>8)}); }
    void Resolve() {
        for (const auto& fixup : fixups) {
            const auto target = labels.at(fixup.label);
            if (fixup.relative) {
                const auto delta=static_cast<long long>(target)-static_cast<long long>(fixup.offset+1);
                if(delta < -128 || delta > 127) throw std::runtime_error("Test branch out of range");
                code[fixup.offset]=static_cast<std::uint8_t>(delta);
            } else {
                const auto address=static_cast<std::uint16_t>(0xE000+target);
                code[fixup.offset]=static_cast<std::uint8_t>(address); code[fixup.offset+1]=static_cast<std::uint8_t>(address>>8);
            }
        }
    }
};

inline std::vector<std::uint8_t> MakeImage(unsigned mapper=0, bool battery=false, bool nes20=false, unsigned submapper=0, bool trainer=false, unsigned region=0) {
    const std::size_t prgSize=mapper==0 || mapper==3?32768:65536, chrSize=8192;
    const std::size_t prgOffset=16+(trainer?512:0), chrOffset=prgOffset+prgSize;
    std::vector<std::uint8_t> rom(chrOffset+chrSize,0);
    rom[0]='N'; rom[1]='E'; rom[2]='S'; rom[3]=0x1A; rom[4]=static_cast<std::uint8_t>(prgSize/16384); rom[5]=1;
    rom[6]=static_cast<std::uint8_t>(((mapper&15)<<4) | 1 | (battery?2:0) | (trainer?4:0));
    rom[7]=static_cast<std::uint8_t>((mapper&0xF0) | (nes20?8:0));
    if(nes20) { rom[8]=static_cast<std::uint8_t>((submapper<<4) | (mapper>>8)); rom[10]=static_cast<std::uint8_t>(mapper==23 && submapper==3?0:battery?0x70:7); rom[12]=static_cast<std::uint8_t>(region); }
    else { rom[8]=1; rom[9]=static_cast<std::uint8_t>(region==1); }
    if(trainer) std::fill_n(rom.begin()+16,512,0x73);
    for(std::size_t i=0;i<prgSize/8192;++i) rom[prgOffset+i*8192]=static_cast<std::uint8_t>(0x40+i);
    for(std::size_t tile=0;tile<chrSize/16;++tile) for(unsigned row=0;row<8;++row) {
        rom[chrOffset+tile*16+row]=row&1?0xAA:0x55;
        rom[chrOffset+tile*16+row+8]=row&1?0x55:0xAA;
    }
    Assembler a;
    a.Emit({0x78,0xD8,0xA2,0xFF,0x9A}); // SEI, CLD, LDX #$ff, TXS
    a.Store(0x2000,0); a.Store(0x2001,0); a.Store(0x4010,0); a.Store(0x4017,0x40);
    a.Emit({0xAD,0x00,0x60,0x85,0x13}); // preserve the loaded battery byte for verification
    a.Label("warm1"); a.Emit({0x2C,0x02,0x20}); a.Branch(0x10,"warm1");
    a.Label("warm2"); a.Emit({0x2C,0x02,0x20}); a.Branch(0x10,"warm2");
    if(mapper==2 || mapper==23) {
        a.Store(0x8000,static_cast<std::uint8_t>(mapper==2?1:2));
        a.Emit({0xAD,0x00,0x80,0x85,0x21});
    }
    if(mapper==23) {
        a.Store(0x6000,1); a.Emit({0xAD,0x00,0x60,0x29,1,0x85,0x22});
        if(nes20 && submapper==3) {
            a.Store(0x6000,3); a.Emit({0xAD,0x00,0x61,0x85,0x25,0x29,1,0x85,0x23});
            a.Store(0x6FFF,2); a.Emit({0xAD,0x00,0x60,0x29,1,0x85,0x24});
            a.Emit({0xAD,0x00,0x70,0x85,0x26});
        }
        a.Store(0xB000,1); a.Store(0xB001,0);
    }
    a.Store(0x2006,0x3F); a.Store(0x2006,0);
    for(const auto value : {0x0F,0x21,0x16,0x30}) a.Store(0x2007,static_cast<std::uint8_t>(value));
    a.Store(0x2006,0x20); a.Store(0x2006,0);
    a.Emit({0xA0,4,0xA2,0,0xA9,0}); a.Label("fill");
    a.Emit({0x8D,0x07,0x20,0xE8}); a.Branch(0xD0,"fill"); a.Emit({0x88}); a.Branch(0xD0,"fill");
    a.Store(0x2005,0); a.Store(0x2005,0); a.Store(0x2000,0); a.Store(0x2001,0x0A);
    a.Store(0x4015,1); a.Store(0x4000,0xBF); a.Store(0x4001,8); a.Store(0x4002,0xFD); a.Store(0x4003,8);
    a.Store(0x0020,0x42);
    a.Label("main");
    a.Store(0x4016,1); a.Store(0x4016,0);
    a.Emit({0xA2,8,0xA9,0,0x85,0x10,0x85,0x11}); a.Label("input");
    a.Emit({0xAD,0x16,0x40,0x4A,0x66,0x10,0xAD,0x17,0x40,0x4A,0x66,0x11,0xCA}); a.Branch(0xD0,"input");
    // Publish only completed reports: frame boundaries may interrupt the next
    // serial read while $10/$11 are still being rotated.
    a.Emit({0xA5,0x10,0x85,0x14,0xA5,0x11,0x85,0x15});
    if(battery) a.Emit({0xA5,0x10,0x8D,0x00,0x60});
    a.Emit({0xE6,0x00}); a.Jump("main"); a.Resolve();
    std::copy(a.code.begin(),a.code.end(),rom.begin()+prgOffset+prgSize-8192);
    // All vectors point to the fixed last 8KB bank.
    for(std::size_t offset=prgOffset+prgSize-6;offset<prgOffset+prgSize;offset+=2) { rom[offset]=0; rom[offset+1]=0xE0; }
    return rom;
}
inline void Write(const std::filesystem::path& path,const std::vector<std::uint8_t>& image) {
    std::filesystem::create_directories(path.parent_path());
    std::ofstream file(path,std::ios::binary);
    if(!file.write(reinterpret_cast<const char*>(image.data()),image.size())) throw std::runtime_error("Could not write NES fixture");
}
}
