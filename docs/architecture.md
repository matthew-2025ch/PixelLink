# 多机型核心与联机架构

当前内置 Game Boy DMG 与 FC/NES 核心。前端、ROM 游戏库和联机基础设施已从具体机型中拆开；GB 联机线、NES 同步协议、网络套接字和房间界面尚待实现。NES 的格式、卡带与验证范围见 [FC/NES 使用说明](nes.md)。

## 模块与依赖

```mermaid
flowchart TD
    App[Application / 独立机型工作区 / ROMLibrary] --> SDL[Frontend Emulator / SDL]
    App --> Registry[CoreRegistry]
    SDL --> Core[IEmulatorCore]
    Registry --> Factory[ICoreFactory]
    Runtime[Runtime BuiltInCores] --> GB[GameBoyCore / GameBoyCoreFactory]
    Runtime --> NES[NESCore / NESCoreFactory]
    NES --> Core
    NES --> Backend[binjnes C11 CPU / PPU / APU / Mapper]
    GB --> Core
    GB --> Machine[原有 GB 硬件实现]
    Room[未来房间与会话协调器] --> Session[PeerSession]
    Session --> Transport[ITransport]
    Transport --> Local[有界进程内通道]
    Transport -. 未来实现 .-> Network[TCP / 加密网络传输]
    Session --> Sync[ISynchronizer]
    Sync -. 未来实现 .-> Serial[GB 串口事件与共享时钟调度]
    Sync -. 未来实现 .-> Lockstep[NES 控制器输入同步]
```

| CMake 目标 | 责任 |
| --- | --- |
| `PixelLink::Core` | 纯 C++ 核心接口、ROM 元数据、注册器，不链接 SDL |
| `PixelLink::GameBoy` | 原有硬件及通用接口的 GB 适配器，不链接 SDL |
| `PixelLink::NES` | 严格 iNES／NES 2.0 解析、NES 适配器与独立存档，不链接 SDL |
| `PixelLinkNESBackend` | vendored binjnes 核心及私有 C 桥，不链接上游前端 |
| `PixelLink::Runtime` | 组合入口，显式选择并注册内置核心 |
| `PixelLink::Emulator` | 通用 SDL 纹理、音频播放、键盘路由 |
| `PixelLinkDesktop` | 机型工作区、游戏库、窗口、标签页、导入、暂停与保存失败恢复 |
| `PixelLink::Netplay` | 消息编解码、会话协商、传输和同步协议接口，不依赖 SDL 或任何机型 |

前端公开头文件不包含 GB 硬件头文件。GB 专用诊断通过 `GameBoy::GetMachine(core)` 显式下转，只有 GB 测试及诊断工具应使用它。

## 独立机型工作区与资源

桌面通过顶部 Game Boy／FC/NES 选择进入不同工作区，由公开的 `Application::SelectConsole` 切换。各机型拥有自己的浏览位置、运行实例和暂停状态；界面呈现与事件处理只面向当前工作区。切走暂停并释放输入、关闭音频，切回仅恢复因切走而暂停的运行。手动／失焦暂停保持不变。

默认游戏根分别为 `assests/gameboy/` 和 `assests/nes/`。所有原有 GB 文件及伴随存档随目录从 `assests/roms/` 迁入 `assests/gameboy/`；Mooneye／Blargg 仍处于其原有子目录，`conceptmap` 不迁移。NES 演示文件位于 `assests/nes/`，可选公开硬件 ROM 留在 `out/nes-test-roms/`。

`--console gb|nes` 选择初始工作区，`--rom` 按扩展名选择对应工作区；两种根目录可通过 `--gb-rom-dir`／`--nes-rom-dir` 分别指定，`--rom-dir` 为 GB 参数的兼容别名。关闭应用会先保存所有工作区，任何失败都阻止实例销毁，方便重试。

## 核心契约

`IEmulatorCore` 提供：

- 核心 ID、兼容版本、帧率和输入端口数量。
- ROM 加载与独立实例生命周期。适配器重新加载 ROM 时创建全新机器。
- `RunFrame()` 的本地逐帧执行。
- 动态分辨率的 ARGB8888 画面视图；视图有效期到下一次核心变更。
- 指定采样率的双声道 float PCM；设备和单声道混合由前端管理。
- 按端口传入的通用手柄状态，含 A/B、方向、Start/Select 和扩展按钮。
- 电池存档能力、显式保存，以及可选的独立存档目录。

GB 适配器内部保留 70,224 T-cycle 帧预算及指令超出预算的余数，灰阶调色板转换也留在适配器内。前端根据核心帧率节拍运行，按实际分辨率创建/重建纹理，保留画面宽高比和最近邻缩放。

`ICoreFactory::Inspect()` 只读文件头和元数据，不创建卡带或读取/写入玩家存档。有效性检查、机型名称、映射器、RAM、电池和存档后缀均由具体工厂提供，前端不再解析 GB 文件头。`.bin` / `.rom` 等共享扩展名要求工厂识别自身格式；注册器按注册顺序尝试匹配扩展名的工厂，因此应避免过于宽松的探测规则。

## 添加其他机型

1. 参照已接入的 `GameBoy` 或 `NES` 模块，实现 `IEmulatorCore` 和 `ICoreFactory`，在工厂中校验该机型格式并声明扩展名。
2. 保持 CPU/PPU/APU、控制器、映射器和电池存储属于该核心。不要将 SDL 或网络代码放进硬件模块。
3. 添加 CMake 目标，并在 `src/PixelLink/Runtime/BuiltInCores.cpp` 注册工厂。
4. 核心注册后，通用纹理尺寸、帧率、PCM 和存档调用保持不变；桌面为新增机型配置工作区、游戏根和格式过滤，复用现有浏览／运行界面。
5. 对特定多人玩法另行实现 `ISynchronizer`；单机核心接入不应以联机实现为前提。

测试或嵌入宿主也可注入自己的注册器：

```cpp
auto registry = std::make_shared<PixelLink::Core::CoreRegistry>();
registry->Register(std::make_shared<MyConsoleFactory>());

PixelLink::Frontend::Emulator emulator(registry);
emulator.LoadROM(romPath);
// 或 ApplicationOptions::cores = registry，让游戏库与运行实例共用它。
```

注册完成后按 `shared_ptr<const CoreRegistry>` 共享，运行期间不修改注册表。`TestUtils::TestCoreFactory` 仅是测试替身，不属于内置核心。

## 存档所有权

单机默认继续使用 ROM 旁的 `.sav` / `.rtc`，保留旧版数据和自动保存行为。游戏库导入根据工厂声明的后缀复制伴随文件，重名时仍避免覆盖已有 ROM 或存档。

联机会话宿主必须为每个“核心 / 游戏 / 玩家 / 档案”分配不同目录，使用同一个 ROM 也不能共用写入路径：

```cpp
emulator.LoadROM(romPath, {.saveDirectory = profileDirectory});
```

GB 的 RAM／RTC 和 NES 的电池 RAM 分别写到所选目录中；仅在实际保存时创建目录，继续通过临时文件原子替换。不会自动从 ROM 旁复制玩家原存档。房间管理层负责目录唯一性及同一档案的并发占用；有意共享一个目录仍会产生写入竞争，核心接口不替宿主自动合并存档。

## 联机分层

### 传输与会话

`ITransport` 是非阻塞、可靠、有序的消息通道。当前实现是线程安全、有界的进程内双向队列。未来 TCP 实现负责流分帧、部分收发、连接、超时和加密；不能把 TCP 的一次读取等同于一个消息。发送失败代表背压或断线，会话会故障退出，不静默丢弃同步数据。

`PeerSession` 代表一个固定对端玩家槽位；未来房间或协调器组合多个通道。启动前提供共同的非零 epoch、玩家槽位及 `SessionSpec`。双方协商以下内容：

- 核心 ID 与核心兼容版本。
- 同步协议 ID 与协议版本。
- 游戏/拓扑兼容配置、玩家数。
- 模拟时间单位的有理数频率。

消息使用 `PXLK` 标记、线格式版本、类型、epoch、玩家、序列、模拟时刻和长度，逐字段采用小端编码，不直接发送 C++ 结构体内存。每条负载最多 64 KiB；每次 `Poll()` 最多处理 64 条消息。旧 epoch 被丢弃，错误玩家、重复/跳号消息、时间倒退、格式错误、协议异常及连接丢失会使会话进入 `Faulted` 并保存原因。

兼容配置由未来的游戏协议负责选择，不能仅凭双方任意填写相同字符串就断言游戏兼容。不同 GB ROM 版本可能可以原生连线，NES 确定性同步通常需要一致的 ROM、配置和初始状态；ROM 身份校验策略应由相应游戏协议确定。通用层不分发 ROM 或玩家存档。

### 同步协议与硬件

`ISynchronizer::OnRemoteEvent()` 接收稳定玩家 ID、模拟时刻和协议负载。时间戳是核心的模拟时间，不能使用网络到达时间替代。接口回调只交付事件，**不会自动推进、暂停或同步核心**；实际协议宿主必须根据会话状态门控机器执行。

| 机型/玩法 | 模拟模型 | 后续同步实现 |
| --- | --- | --- |
| GB 原生连线 | 每名玩家独立机器、ROM、画面和存档 | 串口端点、虚拟线/适配器、共享模拟时间与时钟事件调度 |
| FC/NES 同机多人 | 一台逻辑主机，多个手柄端口 | 按帧输入同步；需要明确初始状态与确定性约束 |
| 其他主机/外设 | 按实际硬件/游戏协议定义 | 新同步协议复用会话与传输 |

GB 连线不能通过“每台机器先跑完整一帧”实现。未来 GB 协议需要将机器推进到共同的串口事件边界，先采样两端输出再移位，并处理 CPU 指令内部时序、外部/内部时钟、取消与重启。现有 `RunFrame()` 是本地播放接口；联机调度需要新增可暂停在事件边界的机型专用能力，而不是在网络消息到达后修改卡带内存或广播按键。

断线和 `Faulted` 后，未来宿主必须暂停整个共享会话并释放按键；不能在缺少远端依赖时继续执行或编造输入。重连默认开始新 epoch；无完整核心及外设快照前不支持原地恢复。硬件时钟主从与网络主机角色互相独立。

## 验证与剩余工作

`ArchitectureTest` 不初始化 SDL，验证注册器、GB 机器隔离、独立 RAM/RTC 路径、消息格式、协商、时间/序列检查、旧 epoch、异常、断线和队列背压。GB/NES 两种协议 ID 的测试验证通用层复用，不表示对应同步算法已经实现。

`DesktopTest` 注入第二种测试核心，验证 256/320×240 动态纹理、50 Hz 帧率、双输入端口、导入后缀与完整窗口生命周期；同时验证真实 NES 接入、GB／NES 双工作区的机器／浏览／选中项保留、暂停与静音恢复、格式隔离、跨机型导入和切换确认保护。退出时分别阻断 GB 或 NES 保存，确认只有全部保存成功后才销毁实例；现有本地游戏 PCM、存档失败恢复及界面截图检查继续保留。

`NESTest` 使用原始测试程序生成真实 NES 指令、图像和声音输入；可选 `NESAccuracyTest` 运行固定版本的公开硬件 ROM。它们验证已接入的 NES 核心，区别于仅检查通用接口的测试替身。

后续工作按依赖推进：扩展 NES 兼容性与玩家 2 输入配置；GB 子帧调度及连线/DMG-07；各机型同步算法；房间生命周期和玩家配置；可靠网络传输及 LAN/WAN 验收。`ProjectPlan.md` 中第二、三阶段的原生联机验收仍保持待完成状态。

## 应用与测试日志

主应用的 `ApplicationLog` 作用域位于 `Application` 生命周期之外，管理启动、退出、总耗时、退出码和异常，包含核心及窗口销毁的耗时。每次运行在项目根 `log/` 创建独立文件，文件名含时间、进程 ID 和运行编号，保留历史不自动裁剪。消息在同一文件中按 debug/info/warn/error 等级标记，`SPDLOG_LEVEL` 决定普通消息阈值；生命周期及显式失败记录即使在 `off` 时也保留。作用域结束后恢复此前的进程日志器。

`PixelLink::TestSupport` 继续负责测试日志与结果；测试写入构建目录 `logs/` 并保留最近十份。应用历史与测试回归产物分开，不因测试运行清理应用日志。

`LoggingTest` 不依赖 SDL，在临时中文目录中验证独立文件、历史保留、debug/info/warn/error 消息与过滤、错误即时刷新、启停／耗时／退出码、显式完成的幂等性、异常退出以及前一个日志器的恢复。测试使用临时日志，不修改主应用历史。
