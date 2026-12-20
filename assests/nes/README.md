# FC / NES 游戏目录

将未压缩的 `.nes` 文件放在这里或其子目录中，在 PixelLink 的 FC/NES 工作区刷新后即可浏览。也可以使用现有“导入 ROM”功能，程序会把文件复制到当前工作区的游戏根目录。

`PixelLink-NES-Demo.nes` 是项目自有演示程序，不包含商业游戏程序或素材。它由 `include/PixelLink/TestUtils/NES.hpp` 中的生成器创建，运行 `NESTest` 后可在构建目录 `NESTest/` 重新生成，演示图像、声音和两个控制器端口的读取。现有桌面键盘映射控制玩家 1。

当前内置文件的 SHA-256：

```text
a5631126c762d08187043c8291453a5ab9d9f17e2dd55207c633ba0bf13d6793  PixelLink-NES-Demo.nes
```

该演示不是《魂斗罗》。商业《魂斗罗》的具体版本兼容性需要用相应 ROM 实际验证。格式限制、Mapper 支持、官方游戏入口和公开测试 ROM 下载方式见 [FC/NES 使用说明](../../docs/nes.md)。

公开硬件测试仍通过 `scripts/fetch_nes_tests.py` 下载至被 Git 忽略的 `out/nes-test-roms/`，不混入日常游戏目录。不要将个人 `.sav` 电池存档提交到仓库。
