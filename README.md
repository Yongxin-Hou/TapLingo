# TapLingo · 三指英音

**用 Mac 三指查词时，顺便听一遍英式发音。**

A small macOS menu bar app that reads one English word aloud alongside Look Up.

把指针移到英文单词上，三指轻点触控板。系统照常显示释义，TapLingo 尝试识别单词并朗读。浮窗会显示读到的词和音源，可以重听。

> **0.3.0 试用版**　部分应用中点句中单词可能误读行首。0.3 增加了优先识别系统黄色高亮的选项，但仍有开启录屏权限后继续提示缺少权限的情况。可以先选中单个英文词，按 Control + Option + D。

## 快速开始

需要 macOS 15.2 或更高版本、触控板和 Apple 命令行工具（macOS SDK 15.2+）。应用在 Mac 上编译并本机签名，尚未经过 Apple 公证。

1. 点击 **Code → Download ZIP**，解压后打开里面的 [TapLingo-0.3](TapLingo-0.3/) 文件夹。这里有 `Install.command`、`Info.plist`、`Sources` 和 `Tests`。升级前先从菜单栏退出旧版 TapLingo。
2. 在终端运行 `xcode-select -p` 检查命令行工具。如果尚未安装，可执行 `xcode-select --install`。阅读[安装脚本](TapLingo-0.3/Install.command)并确认信任后，在 `TapLingo-0.3` 文件夹中打开终端，运行 `/bin/bash Install.command`。
3. 打开安装在 `~/Applications` 的 TapLingo，点「试听 beautiful」测试声音。也可以先选择「仅用系统英音 · 离线」。
4. 打开「系统设置 → 触控板 → 光标与点按」，将「查询与数据检测器」设为三指轻点。在「隐私与安全性 → 辅助功能」中允许 TapLingo 取词。
5. 在备忘录中输入下面这句话。依次轻点 **beautiful**、**garden** 和 **river**，每次关掉前一次查询。对比黄色高亮、浮窗中的单词和听到的读音。

> The beautiful garden is near the river.

| 操作 | 用途 |
| --- | --- |
| 三指轻点 | 尝试朗读指针下的单个英文词 |
| Control + Option + D | 优先朗读选中的词 |
| Control + Option + R | 重听上一个词 |
| 浮窗书本图标 | 联网打开对应的剑桥词条 |
| 菜单栏波形图标 | 切换离线模式、暂停手势、检查上次取词方式 |

## 权限与隐私

- **辅助功能**用于向前台应用查询文字和位置。三指检测使用非公开的 MultitouchSupport 接口，系统更新、设备或其他手势工具可能影响兼容性。
- **屏幕录制**只在开启局部文字识别或高亮优先模式时需要，全新安装默认关闭。识别时截取指针附近的小块画面，由本机 Vision 处理。应用不保存或上传截图。系统授予的权限范围可能大于应用实际读取的范围。
- **默认在线**。TapLingo 会把识别出的词放进网址，通过临时 WebKit 页面访问 Cambridge Dictionary，尝试播放匹配词条的 UK 发音。网页不可用时尝试已安装的系统英国英语语音。程序不打包第三方录音或释义，没有对接官方授权 API，也不代表相关厂商。
- **仅用系统英音**可关闭 TapLingo 的自动联网发音。手动点书本仍会打开网页。macOS 自带查询服务独立运行。处理敏感内容时，请暂停自动取词或直接退出应用。

## 测试与反馈

[使用说明与排查步骤](TapLingo-0.3/README.txt) · [应用源码](TapLingo-0.3/Sources/) · [测试用例](TapLingo-0.3/Tests/)

进入 `TapLingo-0.3` 文件夹，运行 `bash Tests/check.sh` 可检查英文词边界、坐标、高亮区域、模拟网页播放和模拟安装。离线测试环境需要 C 编译器、Node.js 和 Python 3。真机手势、系统权限和在线音源仍需在 Mac 上单独验证。

取词效果会随应用和字号变化，同形异音词不按语境判断。反馈问题时，请用上面的示例句，附上 macOS 版本、应用名称、取词模式、目标词、实际朗读的词和菜单栏显示的音源。请勿附私人文档或未经遮挡的截图。

## English quick start

Download the repository ZIP and extract it. Open the `TapLingo-0.3` folder, review the installer, then run `/bin/bash Install.command` from that folder on macOS 15.2+ with Apple Command Line Tools. Enable Accessibility for text lookup. Select one word and press Control + Option + D to read it, or Control + Option + R to repeat. Optional on-device OCR requires Screen Recording. By default, detected words are sent to Cambridge Dictionary for UK playback. Choose the offline voice for local speech. This experimental build may select the wrong word or fail to recognise screen permission.
