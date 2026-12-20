# FC / NES 核心与 ROM 使用

PixelLink 通过 `NESCore` 接入 [binjnes](https://github.com/binji/binjnes) 的 CPU、PPU、APU、控制器和卡带实现，沿用现有游戏库与 SDL 前端。游戏界面与默认键位沿用现有设计，顶部增加 Game Boy／FC/NES 独立工作区选择；未重构 GB 的指令分派。

## 读取什么文件

使用未压缩的 **`.nes` 文件**，支持本页范围内的 iNES 与 NES 2.0 文件头。文件以 `4E 45 53 1A`（`NES` 和字节 `1A`）开头，描述程序 ROM、图像 ROM、Mapper、镜像方式和存档能力。只改扩展名不能把其他文件变为 NES ROM。

`.zip`、`.7z`、`.rar` 压缩包需要先解压；`.fds` 磁碟、`.nsf` 音乐和 PC 游戏安装程序不在当前加载范围内。`.sav` 是与 ROM 同名的电池存档，不是游戏文件。

可以将 `.nes` 放入 `assests/nes/` 或其子目录，在顶部选择 FC/NES 工作区后刷新，也可以使用现有“导入 ROM”、拖放或命令行打开：

```powershell
out/build/local-msvc/Release/PixelLink.exe --console nes
out/build/local-msvc/Release/PixelLink.exe --nes-rom-dir "D:/Games/FC" --rom "D:/Games/FC/example.nes"
```

NES 工作区的游戏库、预览与文件选择器使用 `.nes` 格式；`--rom` 会按扩展名切到正确工作区。导入会复制 ROM 和同名 `.sav` 至 NES 游戏根，继续避免覆盖已有文件。GB 默认资源位于独立的 `assests/gameboy/`。

两个工作区各自保留浏览与运行状态。切走会暂停、释放输入并关闭音频；切回只恢复因切走而暂停的游戏，手动／失焦暂停不自动解除。关闭应用前保存两个工作区，任一失败都保留实例供重试。

## 当前硬件范围

画面为 256×240，按 ROM 区域设置使用 NTSC、PAL 或 Dendy 时序。NES 生成的单声道样本复制为项目统一的双声道 float PCM，由现有 SDL 播放。核心接口支持两个独立手柄端口；**现有前端仅为玩家 1 绑定键盘**，玩家 2 的键位、手柄分配和远程联机仍待实现。

| Mapper | 支持的卡带类型 |
| --- | --- |
| 0 | NROM |
| 1 | MMC1 |
| 2 | UxROM |
| 3 | CNROM |
| 4 | MMC3 |
| 7 | AxROM |
| 23 | VRC2 / VRC4，包括 NES 2.0 子类型 3 的 VRC2b |

NES 2.0 的 Mapper 23 接受子类型 0–3，其他 Mapper 当前仅接受子类型 0。Mapper 23／子类型 3 使用 VRC2b 的单 bit 锁存，不能声明 PRG-RAM 或电池；带这些声明的文件会被拒绝。未覆盖的 Mapper、子类型或存储组合会明确报错，不表示 binjnes 上游的所有板型都已在 PixelLink 中开放或验收。

当前解析器的存储限制：

- PRG-ROM 为 16 KB–8 MB，容量须为 2 的幂；NROM、CNROM 限制为 16 或 32 KB，AxROM 至少为 32 KB。
- 非零 CHR-ROM 最多 2 MB，容量须为 2 的幂；或使用 8、16、32 KB 的独立 CHR-RAM。
- PRG-RAM 仅接受 0、8、16、32、64 KB；电池标志需要对应的可保存 RAM。
- 四屏命名表当前仅接受 Mapper 4。
- 支持 512 字节 Trainer；拒绝截断数据和不支持的文件头组合。
- 暂不支持 NES 2.0 的指数 ROM 大小编码、混合易失／电池 PRG-RAM、持久化 CHR-RAM、混合 CHR-ROM／CHR-RAM、附加 ROM 芯片及 VS／PlayChoice 主机类型。

具体判断以 `src/PixelLink/NES/ROM.cpp` 为准。iNES 文件中的旧工具签名需要先修复，当前解析器不会猜测并忽略损坏的元数据。

## 《魂斗罗》的版本

经典美版 NES《Contra》常见使用 UxROM / Mapper 2；日版 FC《魂斗罗》使用 VRC2b / Mapper 23。两种 Mapper 都已接入，实际仍应以目标 ROM 的文件头和版本为准。当前没有商业《魂斗罗》ROM 的实机流程验收记录，Mapper 测试不等于完成游戏通关兼容性验收。

官方游戏入口为 [KONAMI 周年合集](https://www.konami.com/games/50th/ac/contra/jp/ja/)和 [Steam《Contra Anniversary Collection》](https://store.steampowered.com/app/1018020/Contra_Anniversary_Collection/)。这些页面提供可运行游戏的购买／介绍，不是独立 `.nes` 文件下载地址。

无需商业 ROM 也可以检查本次接入。默认 `assests/nes/PixelLink-NES-Demo.nes` 即是 PixelLink 自有的演示 ROM；运行 `NESTest` 后也会在构建目录 `NESTest/PixelLink-NES-Demo.nes` 重新生成，可通过现有游戏库导入。它演示图像、声音和控制器读取，不包含《魂斗罗》的程序或素材。

## 存档

有电池 RAM 的卡带默认读写 ROM 旁的同名 `.sav`。核心支持 `Core::LoadOptions::saveDirectory`，可以为不同玩家／档案指定不同目录；新档案不会自动复制 ROM 旁的原存档。写入采用同目录临时文件完成后替换，显式保存失败会保留当前实例，便于重试。

`.sav` 仅保存电池 RAM。当前没有面向用户的完整 NES 状态快照、回滚或远程会话恢复功能。

## 构建与测试

核心单元／集成测试使用仓库中的原始测试程序动态生成 ROM，验证文件头、CPU 执行、图像、声音、双端口、Mapper 2／23 和存档隔离。`DesktopTest` 还覆盖真实 NES 与 GB 双工作区状态、自动暂停／条件恢复和退出保存失败恢复；`LoggingTest` 独立验证应用运行日志：

```powershell
cmake --build out/build/local-msvc --config Release --target PixelLink NESTest DesktopTest LoggingTest --parallel
ctest --test-dir out/build/local-msvc -C Release -R '^(NESTest|DesktopTest|LoggingTest)$' --output-on-failure
```

公开准确性 ROM 是可选输入，不随仓库分发，构建时也不会自动联网下载。获取固定版本后再显式启用：

```powershell
python scripts/fetch_nes_tests.py
cmake -S . -B out/build/local-msvc "-DPIXELLINK_NES_ACCURACY_ROM_DIR=D:/Documents/Code/PixelLink/out/nes-test-roms"
cmake --build out/build/local-msvc --config Release --target NESTest --parallel
ctest --test-dir out/build/local-msvc -C Release -R '^NESAccuracyTest$' --output-on-failure
```

上例路径按本机仓库位置修改。获取脚本按固定提交和 SHA-256 验证 36 个 ROM 与四份原作者说明，写入被 Git 忽略的 `out/nes-test-roms/`，并生成 `manifest.json`。`--verify-only` 可在本地重新检查，不发起下载。脚本拒绝覆盖内容不符的现有文件。

| 套件 | 数量 | 验证内容 |
| --- | ---: | --- |
| `instr_test-v5/rom_singles` | 16 | 指令行为、寻址、栈和中断返回 |
| `instr_timing/rom_singles` | 2 | 指令和分支时序 |
| `ppu_vbl_nmi/rom_singles` | 10 | VBlank／NMI 与奇偶帧时序 |
| `apu_test/rom_singles` | 8 | 长度计数器、IRQ、DMC 与声音时序 |

测试通过情况以对应配置的实际日志为准；这些选定用例不等于完整上游测试集或所有游戏的兼容性认证。

公开资源入口：

- [NES 测试 ROM 固定版本](https://github.com/christopherpow/nes-test-roms/tree/95d8f621ae55cee0d09b91519a8989ae0e64753b)
- [直接下载 CPU 基础测试 `.nes`](https://raw.githubusercontent.com/christopherpow/nes-test-roms/95d8f621ae55cee0d09b91519a8989ae0e64753b/instr_test-v5/rom_singles/01-basics.nes)
- [测试原作者说明](https://github.com/christopherpow/nes-test-roms/blob/95d8f621ae55cee0d09b91519a8989ae0e64753b/instr_test-v5/readme.txt)

## 运行日志

主应用每次运行在项目根 `log/` 写入一份独立日志，按 `debug`／`info`／`warn`／`error` 等级记录，并包含启停、总耗时和退出码；不自动删除历史。设置 `SPDLOG_LEVEL=debug` 可启用详细日志，生命周期及显式失败记录不受 `off` 等阈值影响。常规测试程序仍写入构建目录 `logs/`，遵循现有最近十份测试日志保留策略；`LoggingTest` 在自己的临时目录验证日志，不清理应用历史。

## 第三方来源

`external/binjnes/` 固定为上游提交 `e2f5871a28ff189daa82b70be9324a42e2aaf9fd` 的核心子集，使用 MIT 许可证。分发时保留其 `LICENSE`；本地集成补丁记录在 `external/binjnes/UPSTREAM.md`。上游前端、线程设施和测试 ROM 子模块未引入项目。
