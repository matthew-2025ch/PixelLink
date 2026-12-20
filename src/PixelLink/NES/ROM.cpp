#include <array>
#include <format>
#include <fstream>
#include <stdexcept>

#include <PixelLink/NES/ROM.hpp>

namespace PixelLink::NES {
namespace {
std::uint32_t RAMSize(const unsigned shift) { return shift == 0 ? 0 : 64u << shift; }
bool PowerOfTwo(const std::uint32_t value) { return value != 0 && (value & (value - 1)) == 0; }
}
std::string ROMDescription::MapperName() const {
    switch (mapper) {
    case 0: return "NROM (0)";
    case 1: return "MMC1 (1)";
    case 2: return "UxROM (2)";
    case 3: return "CNROM (3)";
    case 4: return "MMC3 (4)";
    case 7: return "AxROM (7)";
    case 23: return submapper == 3 ? "VRC2b (23)" : "VRC2/4 (23)";
    default: return std::format("Mapper {}", mapper);
    }
}
double ROMDescription::FramesPerSecond() const noexcept {
    return region == Region::NTSC ? 21'477'272.0 / 357'366 : 26'601'712.0 / 531'960;
}

ROMDescription InspectROM(const std::filesystem::path& path) {
    std::ifstream file(path, std::ios::binary);
    std::array<std::uint8_t, 16> h{};
    if (!file.read(reinterpret_cast<char*>(h.data()), h.size())) throw std::runtime_error("NES ROM 文件头不完整或无法读取");
    if (h[0] != 'N' || h[1] != 'E' || h[2] != 'S' || h[3] != 0x1A)
        throw std::runtime_error("不是有效的 .nes 文件：需要 iNES / NES 2.0 文件头");
    ROMDescription result;
    const auto format = h[7] & 0x0C;
    if (format != 0 && format != 8) throw std::runtime_error("暂不支持此旧版或损坏的 NES 文件头");
    result.nes20 = format == 8;
    if ((h[7] & 3) != 0) throw std::runtime_error("当前 NES 核心支持普通 FC/NES，暂不支持 VS / PlayChoice 主机");
    result.mapper = static_cast<std::uint16_t>((h[6] >> 4) | (h[7] & 0xF0));
    result.battery = (h[6] & 2) != 0;
    result.trainer = (h[6] & 4) != 0;
    result.verticalMirroring = (h[6] & 1) != 0;
    result.fourScreen = (h[6] & 8) != 0;
    std::uint32_t prgBanks = h[4], chrBanks = h[5];
    if (result.nes20) {
        result.mapper |= static_cast<std::uint16_t>((h[8] & 15) << 8);
        result.submapper = h[8] >> 4;
        if ((h[9] & 15) == 15 || (h[9] >> 4) == 15)
            throw std::runtime_error("暂不支持 NES 2.0 指数编码的 ROM 大小");
        prgBanks |= (h[9] & 15) << 8;
        chrBanks |= (h[9] >> 4) << 8;
        const auto ram = RAMSize(h[10] & 15), nvram = RAMSize(h[10] >> 4);
        if (ram != 0 && nvram != 0) throw std::runtime_error("暂不支持同时存在易失与电池 PRG-RAM 的 NES 2.0 卡带");
        result.prgRAMBytes = ram + nvram;
        if (nvram != 0 && !result.battery) throw std::runtime_error("NES 2.0 电池存档标志与 RAM 描述不一致");
        if ((h[11] >> 4) != 0) throw std::runtime_error("暂不支持持久化 CHR-RAM 卡带");
        result.chrRAMBytes = RAMSize(h[11] & 15);
        switch (h[12] & 3) {
        case 0: case 2: result.region = Region::NTSC; break;
        case 1: result.region = Region::PAL; break;
        case 3: result.region = Region::Dendy; break;
        }
        if ((h[14] & 3) != 0) throw std::runtime_error("暂不支持带附加 ROM 芯片的 NES 2.0 文件");
    } else {
        for (unsigned i = 12; i < 16; ++i) if (h[i] != 0) throw std::runtime_error("NES 文件头含旧工具签名，请先修复文件头");
        result.prgRAMBytes = (h[8] == 0 ? 1u : h[8]) * 8192;
        result.chrRAMBytes = chrBanks == 0 ? 8192 : 0;
        result.region = (h[9] & 1) != 0 ? Region::PAL : Region::NTSC;
    }
    result.prgBytes = prgBanks * 16384;
    result.chrBytes = chrBanks * 8192;
    switch (result.mapper) {
    case 0: case 1: case 2: case 3: case 4: case 7: case 23: break;
    default: throw std::runtime_error(std::format("暂不支持 NES Mapper {}", result.mapper));
    }
    if ((result.mapper == 23 && result.submapper > 3) || (result.mapper != 23 && result.submapper != 0))
        throw std::runtime_error(std::format("暂不支持 Mapper {} 的子类型 {}", result.mapper, result.submapper));
    if (result.prgBytes < 16384 || result.prgBytes > 8 * 1024 * 1024 || result.chrBytes > 2 * 1024 * 1024)
        throw std::runtime_error("NES ROM 大小超出支持范围");
    if (!PowerOfTwo(result.prgBytes) || (result.chrBytes != 0 && !PowerOfTwo(result.chrBytes)))
        throw std::runtime_error("当前仅支持容量为 2 的幂次方的 PRG / CHR 存储芯片");
    if (result.mapper == 7 && result.prgBytes < 32768)
        throw std::runtime_error("AxROM 的 PRG-ROM 至少需要 32 KB");
    if (result.fourScreen && result.mapper != 4)
        throw std::runtime_error("当前仅在 MMC3 卡带上支持四屏幕显存布局");
    if ((result.mapper == 0 || result.mapper == 3) && result.prgBytes > 32768)
        throw std::runtime_error("NROM / CNROM 的 PRG-ROM 大小必须是 16 或 32 KB");
    if (result.prgRAMBytes > 65536 || result.prgRAMBytes % 8192 != 0 || (result.prgRAMBytes != 0 && !PowerOfTwo(result.prgRAMBytes)))
        throw std::runtime_error("当前支持 0–64 KB、以 8 KB 为单位的 PRG-RAM");
    if (result.battery && result.prgRAMBytes == 0) throw std::runtime_error("卡带声明电池存档但未提供可保存的 PRG-RAM");
    if (result.mapper == 23 && result.submapper == 3 && (result.battery || result.prgRAMBytes != 0))
        throw std::runtime_error("VRC2b 子类型仅支持单比特锁存器，不能声明 PRG-RAM");
    if ((result.chrBytes == 0 && (result.chrRAMBytes < 8192 || result.chrRAMBytes > 32768)) ||
        (result.chrBytes != 0 && result.chrRAMBytes != 0))
        throw std::runtime_error("当前需要 CHR-ROM 或 8–32 KB 的独立 CHR-RAM");
    const std::uintmax_t expected = 16ull + (result.trainer ? 512 : 0) + result.prgBytes + result.chrBytes;
    if (std::filesystem::file_size(path) < expected) throw std::runtime_error("NES ROM 文件被截断，PRG / CHR 数据不完整");
    return result;
}
}
