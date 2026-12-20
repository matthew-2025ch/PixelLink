# PixelLink

Windows / SDL3 模拟器前端，采用可注册的多机型核心架构；目前内置 Game Boy DMG 与 FC/NES 核心，支持 ROM 游戏库、声音、键盘输入和电池存档。

界面依照 `assests/conceptmap/`，使用深色游戏库与独立游戏画面、右侧操作说明；顶部可切换 **Game Boy** 与 **FC/NES** 工作区。
多机型接入、玩家存档隔离和联机扩展方式见 [架构说明](docs/architecture.md)。
FC/NES 的 `.nes` 格式、支持的卡带和测试方式见 [FC/NES 使用说明](docs/nes.md)。真实联机协议仍待实现。

## 运行

本机 Visual Studio 构建的程序：`out/build/local-msvc/Release/PixelLink.exe`；
下方 Ninja 构建示例的程序位于 `out/build/release/PixelLink.exe`。将同目录的 `SDL3.dll`
保留在程序旁边，双击即可打开中文游戏库，无需通过测试程序运行游戏。

项目在 `assests/` 下按机型保存两个独立游戏根，递归扫描各自的子目录：

| 工作区 | 默认目录 | ROM 格式 |
| --- | --- | --- |
| Game Boy | `assests/gameboy/` | `.gb`、兼容 DMG 的 `.gbc`、`.rom`、`.bin` |
| FC/NES | `assests/nes/` | `.nes`（iNES／限定范围的 NES 2.0） |

扩展名不区分大小写；存档、清单和说明文件不会当作 ROM。GB 的 Mooneye、Blargg 测试仍保留在 `assests/gameboy/` 的原有子目录中；`assests/nes/PixelLink-NES-Demo.nes` 是项目自有演示程序。公开 NES 硬件测试通过脚本下载到被 Git 忽略的 `out/`。
界面采用文件资源管理器式双标签页：**ROM 游戏库**浏览文件夹，**游戏**运行当前游戏。
左栏浏览当前目录的子文件夹（多于两个时可翻页），中间显示 ROM 列表；右侧预览展示游戏标题、
机型兼容性、文件大小、卡带类型和电池存档支持。预览不会启动游戏或创建存档。

- 单击左栏子目录进入文件夹；中间单击选择，双击或按 Enter 启动游戏；右侧“开始游玩”按钮切换到游戏标签页。
- 使用 Alt+← / → 后退和前进，或使用上一级、地址栏导航；Ctrl+L 输入文件夹路径，Enter 打开，Ctrl+A 清空后重输。
- 点击搜索框或按 Ctrl+F 搜索当前文件夹及游戏库已索引的后代 ROM；Esc 清空搜索，F5 刷新。
- 方向键、Page Up/Down 和滚轮浏览列表；Ctrl+Tab 切换两个标签页。
- 点击“导入 ROM”或按 Ctrl+O 打开原生文件选择窗口，可批量选择。
- 也可以将 ROM 文件拖到游戏库窗口。
- 可从电脑任意位置选择 ROM，导入会复制到对应机型的游戏根（GB 为 `assests/gameboy/`，NES 为 `assests/nes/`），同时复制核心声明的伴随存档；GB 为 `.sav` / `.rtc`，NES 为 `.sav`。
  同内容、同名 ROM 复用已有条目；不同内容的重名文件自动添加编号。
  现有 ROM 和存档不会被覆盖。无效、截断或不支持的 ROM 会显示错误。

可通过参数指定位置：

```powershell
out/build/release/PixelLink.exe --console nes
out/build/release/PixelLink.exe --gb-rom-dir "D:/Games/GameBoy" --nes-rom-dir "D:/Games/FC"
out/build/release/PixelLink.exe --rom "D:/Games/FC/example.nes"
```

`--console gb|nes` 指定启动工作区；`--rom` 根据扩展名切到对应工作区，打开外部 ROM 时先复制到该机型游戏库再启动，存档写在副本旁。
`--gb-rom-dir`、`--nes-rom-dir` 分别指定两个机型的目录，不能指向同一目录；旧参数 `--rom-dir` 保留为 `--gb-rom-dir` 的兼容别名。未指定启动机型时进入 Game Boy 工作区。

## 游戏操作与存档

| 操作 | 按键 |
| --- | --- |
| 方向 | 方向键 |
| A / B | Z / X |
| Start / Select | Enter / Backspace |
| 暂停 / 继续 | 空格 |
| 静音 / 开启声音 | M |
| 保存 | F5，或“保存”按钮 |
| 返回游戏库，保留当前游戏 | Esc，或点击 ROM 标签页 |
| 保存并结束游戏 | “保存并结束”按钮 |

两个工作区分别保留浏览位置、当前游戏及暂停状态。在顶部切换机型时，切走的游戏会自动暂停、释放输入并关闭音频流；切回时仅恢复因工作区切换而暂停的运行，手动暂停或失焦暂停的游戏继续保持暂停。切换工作区不会结束另一机型的游戏。

窗口失去焦点时自动暂停并释放按键。暂停时关闭旧音频流，继续时重新创建，
避免积压声音。每次进入游戏都创建全新的模拟器，切换游戏不会沿用上一个游戏的 CPU、RAM 或音频状态。
切到游戏库会暂停并释放按键，切回游戏时恢复此前正在运行的游戏；手动暂停或失焦暂停的游戏需手动继续。
在同一工作区选择另一款游戏时，若旧游戏支持电池存档，会提示“保存并切换”或“取消”。
保存成功后新游戏才替换旧的运行实例，保存失败时保留旧游戏并允许重试；取消不切换。
无电池存档的旧游戏直接切换。“覆盖”只指替换运行中的游戏，不覆盖 ROM 或另一款游戏的存档。

支持电池存档的卡带会自动读取 ROM 旁同名 `.sav`，MBC3 RTC 使用 `.rtc`。
每 30 秒自动保存；结束游戏、切换同一工作区的游戏和关闭应用前也会保存。
关闭应用会先保存所有工作区；任一保存失败则保留所有运行实例，显示错误以便修复后重试。
写入通过同目录临时文件完成后再替换，避免失败写入直接截断旧存档。
保存失败时显示错误，并保留当前游戏，阻止替换或关闭，便于修复路径权限后重试。

这是游戏的电池存档，不是任意时刻的完整模拟器快照。没有电池存档的 ROM 会显示说明。
GB 核心模拟 DMG；兼容 DMG 的 `.gbc` 可运行，CGB 专用 ROM 会明确提示不支持。
FC/NES 核心支持 iNES 与限定范围的 NES 2.0 `.nes`，当前开放 Mapper 0、1、2、3、4、7、23。
前端沿用现有游戏布局和玩家 1 键位，增加了独立工作区选择；双控制器 API 已提供，玩家 2 的键位与联机尚未接入。
《魂斗罗》的官方游戏入口为 [Steam 周年合集](https://store.steampowered.com/app/1018020/Contra_Anniversary_Collection/)，该商品不是独立 `.nes` 下载。

## 应用运行日志

每次启动 PixelLink 都会在项目根目录 `log/` 新建一份独立运行日志，包含启动、退出、总运行耗时及运行中记录。历史应用日志不会自动删除；该目录与 `assests/` 分开，也不依赖程序当前的工作目录。

同一日志文件按 `debug`、`info`、`warn`、`error` 等级标注消息，不按等级拆成多个文件。默认阈值为 `info`，可通过 `SPDLOG_LEVEL` 开启详细记录，例如：

```powershell
$env:SPDLOG_LEVEL = 'debug'
out/build/local-msvc/Release/PixelLink.exe --console nes
```

`debug` 会包含更高等级的消息；`warn`、`error` 可分别减少输出范围。启动、退出和显式失败记录始终保留，即使设置了更高阈值或 `SPDLOG_LEVEL=off`，每次运行的文件仍包含生命周期及退出状态。测试程序使用下文的构建目录 `logs/` 策略，与应用的 `log/` 历史互不混用。

## 构建与测试

### C++ include 规范

项目的 `include/`、`src/` 和 `Test/` 使用以下顺序，同一组内按头文件路径排序，
非空组之间留一个空行。Windows 平台条件及 `NOMINMAX` 等保护宏保留在系统头文件组。
此规则不改动 `external/` 下的第三方源码。

```cpp
#include <filesystem>
#include <string>

#include <PixelLink/Frontend/Application.hpp>

#include <SDL3/SDL.h>
#include <spdlog/spdlog.h>
```

### 构建命令

初始化 SDL 和 spdlog 子模块，在 Visual Studio 的 **x64 Native Tools Command Prompt** 中构建：

```powershell
git submodule update --init --recursive
cmake -S . -B out/build/release -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build out/build/release --target PixelLink GameBoyTest DesktopTest FrontendTest ArchitectureTest NESTest LoggingTest --parallel
ctest --test-dir out/build/release -R '^(GameBoyTest|DesktopTest|ArchitectureTest|NESTest|LoggingTest)$' --output-on-failure
```

### 依赖版本管理

SDL 和 spdlog 通过 Git 子模块固定到精确提交；binjnes 核心子集直接存入仓库，来源和补丁单独记录。依赖不自动跟随上游分支：

| 依赖 | 固定提交 | 说明 |
| --- | --- | --- |
| SDL | `829a65d769d935c4852f8159e964312c0957260a` | 官方稳定发布版 [3.4.18](https://github.com/libsdl-org/SDL/releases/tag/release-3.4.18)，标签 `release-3.4.18` |
| spdlog | `79524ddd08a4ec981b7fea76afd08ee05f83755d` | v1.17.0 |
| binjnes | `e2f5871a28ff189daa82b70be9324a42e2aaf9fd` | MIT；核心子集及集成补丁见 [UPSTREAM.md](external/binjnes/UPSTREAM.md) |

正常初始化或同步使用 `git submodule update --init --recursive --checkout`。
上游新增提交、执行 fetch 或更新主项目时，不会自动切换到 SDL 上游最新版本；
子模块仍以主项目记录的提交为准。不要在日常同步中使用 `git submodule update --remote`。

需要 SDL 的修复或新功能时，单独进行依赖升级，优先选择稳定发布标签；
重新构建 Debug / Release，运行 `GameBoyTest`、`DesktopTest` 和
`DesktopTest --real-devices`，再检查实际游戏画面和声音。
验收通过后，将新的子模块提交指针与本节版本记录一起提交到主仓库。

Android 工程中的 `.project`、`.classpath` 和 `.settings` 内的 Eclipse / Buildship
配置是本地 IDE 生成文件，不应提交为 SDL 源码修改。本机已在 SDL 子模块的
Git 本地排除配置中忽略这类文件；该配置不会修改上游 SDL，也不随主仓库传播。

本机中文 MSVC 的 `/showIncludes` 前缀被 CMake 自动识别成乱码，需要在配置时加：
`"-DPIXELLINK_MSVC_INCLUDE_PREFIX=注意: 包含文件:"`。
此选项仅覆盖 Ninja 的依赖识别前缀；其它语言或生成器保持默认。

- `LoggingTest`：在独立临时目录验证中文日志路径、每次运行的独立文件、历史保留、级别过滤、错误即时刷新、启停／耗时／退出码、异常退出及原日志器恢复，不初始化 SDL。
- `ArchitectureTest`：无 SDL 的核心注册、独立玩家 RAM/RTC、联机会话协商、编解码、顺序和断线/背压回归。
- `NESTest`：自有 NES 测试 ROM 验证加载、CPU／PPU／APU、双端口、Mapper 2／23 与独立存档；生成可导入的演示 ROM。
- `NESAccuracyTest`：显式配置公开测试 ROM 路径后启用，覆盖选定的 36 个 CPU／PPU／APU ROM。获取脚本、下载链接与范围见 [FC/NES 使用说明](docs/nes.md#构建与测试)。
- `GameBoyTest`：核心单元测试、40 个 Mooneye ROM 和 12 个 Blargg DMG APU ROM。
- `DesktopTest`：自动音频检查、ROM 导入、中文路径、输入、暂停、存档、失败恢复、
  两款本地游戏 PCM 和窗口截图；验证真实 NES 接入，以及 GB／NES 双工作区的机器和浏览状态保留、声音／暂停恢复、格式隔离、跨机型导入、切换确认保护和保存失败时保留全部实例。正常运行使用 dummy 视频、音频驱动，不弹出交互窗口。
- `DesktopTest --real-audio`：隐藏测试窗口，使用真实音频设备进行有时长上限的播放检查。
  它验证设备打开和样本提交，声音是否悦耳或完全准确仍需要实际听音确认。
- `DesktopTest --real-devices`：隐藏窗口，使用原生视频后端和真实音频设备验证绘制、呈现和播放。
- `FrontendTest`：保留原来的交互游戏测试，需要手动关闭窗口，标签为 `interactive`。

测试程序的日志和截图在构建目录 `logs/`、`DesktopTest/`（区别于主应用的项目根 `log/`）；测试生成的 ROM、存档在专用临时目录中清理，
不会修改游戏库中的存档。阶段进度见 `ProjectPlan.md`。

Visual Studio 多配置构建使用 `--config Release`（或 `Debug`），运行 CTest 时使用
`-C Release`（或 `-C Debug`），例如：

```powershell
cmake --build out/build/local-msvc --config Release --target PixelLink GameBoyTest DesktopTest FrontendTest ArchitectureTest NESTest LoggingTest --parallel
ctest --test-dir out/build/local-msvc -C Release -R '^(GameBoyTest|DesktopTest|ArchitectureTest|NESTest|LoggingTest)$' --output-on-failure
```

### 测试结构与日志

测试入口位于 `Test/PixelLink/{GameBoy,Desktop,Frontend,Architecture,NES}/Main.cpp`；
硬件与桌面共享套件在 `include/PixelLink/Test/TestSuites.hpp` 声明，架构及 NES 测试由各自入口组织；独立日志测试入口位于 `Test/PixelLink/Logging/Main.cpp`。新增用例使用 `Test::run` 和 `CHECK`；
失败会输出诊断并使程序返回非零状态。硬件 ROM 清单由
`HardwareAccuracyTest.cpp` 和 `APUAccuracyTest.cpp` 显式维护，缺失 ROM 按失败处理。
ROM 来源、固定版本和 SHA-256 保存在 `assests/gameboy/` 对应子目录的清单中。

`GameBoyTest`、`DesktopTest`、`FrontendTest`、`ArchitectureTest` 和 `NESTest` 共享带时间戳的日志，记录每项用例的结果和耗时，构建目录的 `logs/`
合计保留最近 10 份测试运行日志。`LoggingTest` 使用自己的临时目录检查应用日志生命周期，不占用这个保留池，也不写入主应用的 `log/`。通过环境变量 `SPDLOG_LEVEL=debug` 可开启更详细的输出。
桌面测试的共享夹具位于 `Test/PixelLink/Desktop/TestUtils.cpp`，声明位于
`include/PixelLink/TestUtils/Desktop.hpp`；测试入口与日志策略由 `PixelLink::TestSupport`
管理，通用日志工具由 `PixelLink::Utils` 提供。

## DMG 准确性与阶段验收

当前目标是 DMG 模拟。CPU、定时器、中断、DMA、串口、映射器、RTC、声音、输入和电池存档
已有自动回归；声音和存档也已由用户实际确认。

PPU 使用逐 dot 的背景/窗口取数器、背景与精灵像素 FIFO，在像素输出时读取调色板，
不再于扫描线结束后整行重画。实现包含分阶段图块与低/高位平面读取、细滚动丢弃、
窗口取数重启、WY 触发锁存、OAM 搜索及精灵取数停顿、透明与优先级混合、LCD 关闭清空。
回归覆盖绘制中途的调色板、滚动、窗口开关和存储写入，以及逐次/批量时钟推进的一致性。
实现参考 [Pan Docs Pixel FIFO](https://github.com/gbdev/pandocs/blob/master/src/pixel_fifo.md)
和 [Rendering](https://github.com/gbdev/pandocs/blob/master/src/Rendering.md)。

准确性以所选的 40 个 Mooneye、12 个 Blargg DMG 音频 ROM 和核心回归为验收范围，
不等于通过完整上游测试集或覆盖所有硬件修订。CGB/SGB 专用行为、实际 boot ROM 启动、
OAM corruption 和未经独立硬件 ROM 覆盖的极端寄存器竞争/芯片差异仍属于后续扩展。
串口当前提供核心逐位传输能力。第二阶段计划在单机运行多个独立实例，模拟双人联机线和
DMG-07 四人适配器；第三阶段再将原生联机通信扩展到局域网和广域网。
每名玩家持有自己的 ROM、模拟器状态和存档，游戏支持的人数及联机方式由原作协议决定。

2026-10-25 FIFO 回归：Debug / Release 的 `GameBoyTest` 均 **211/211** 通过，
包括 **17 项 FIFO 回归、40 个 Mooneye、12 个 Blargg 音频 ROM**；
两种配置的核心与桌面 CTest 均 **2/2** 通过，两款本地游戏截图已检查。
Release 的 `DesktopTest --real-devices` 也通过 Windows 视频和 WASAPI 真实设备检查，
日志为 `out/fifo-device-tests.log`。
记录位于 `out/fifo-release-tests.log`、`out/fifo-debug-tests.log`，
JUnit 结果为构建目录中的 `fifo-release-results.xml`、`fifo-debug-results.xml`。
