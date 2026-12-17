# 星海小站 · UmiClock

为 8.8 英寸长条副屏设计的离线像素时钟。横屏看海岸列车，竖屏看星空下的时分，显示本机时间、日期和星期。

![星海小站横屏预览](docs/preview.png)

## 下载

从 [Releases](https://github.com/kabaneirui/UmiClock/releases/latest) 下载对应平台的应用，无需下载源码。

- [Windows 10/11 x64](https://github.com/kabaneirui/UmiClock/releases/latest/download/UmiClock.exe)：直接运行 `UmiClock.exe`。
- [macOS 12+](https://github.com/kabaneirui/UmiClock/releases/latest/download/UmiClock-macOS-universal.zip)：解压后打开「星海小站.app」，支持 Apple 芯片和 Intel。

Windows 版未签名，macOS 版使用本地临时签名、未经公证，系统可能提示无法验证开发者。

## 使用

将副屏设为扩展显示器。启动时会尝试识别长条副屏；没有找到时以小窗打开。右键选择目标显示器，也可以把小窗拖到副屏再双击全屏。

- **右键**：切换显示器、画面亮度、秒数和动画。
- **空格**：开始或取消 25 分钟专注计时。
- **单击猫咪**：送它一颗爱心。宽屏下点击其他地方可以召唤列车。
- **Esc**：从全屏返回小窗，在小窗中再次按下退出。

## 从源码构建

以下命令在 macOS 上运行，需要 Xcode 命令行工具、GNU Make、Python 3 和 Pillow。交叉编译 Windows 版本还需要 Zig 0.13.0。

```sh
python3 -m venv .venv
source .venv/bin/activate
python3 -m pip install Pillow
make UmiClock.exe   # Windows x64，zig 需在 PATH 中，也可传入 ZIG=/path/to/zig
make mac            # macOS 通用应用
make test           # 用 AddressSanitizer 和 UBSan 测试离屏渲染
```

`art/prepare.py` 从原画生成内嵌背景和图标。`src/umi.c` 是两端共用的绘制引擎，`src/win.c` 和 `src/mac.m` 分别负责 Win32 与 AppKit 窗口和交互。
