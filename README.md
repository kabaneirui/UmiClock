# 星海小站 · UmiClock

为 8.8 英寸长条副屏设计的像素时钟。横屏看海岸列车，竖屏看星空下的时分。时钟和主题可完全离线使用，设置城市后可显示气温并联动天气。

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

## 性能监控（Windows）

右键勾选「性能监控（FPS / CPU / GPU）」即可在副屏显示每秒更新的读数。此功能默认关闭，记住上次开关状态。

- **FPS**：启动 [RivaTuner Statistics Server（RTSS）](https://www.guru3d.com/download/rtss-rivatuner-statistics-server-download/)，再启动游戏。星海小站只读 RTSS 提供的帧率，不会在游戏内加一层显示。仅显示 RTSS 已识别的**前台游戏**；切走、未运行 RTSS 或游戏未被识别时显示 `--`。
- **CPU / GPU**：不需要 RTSS。CPU 显示整机使用率；GPU 显示所有显卡中最忙引擎的使用率，不是显存占用。计数器暂时不可用时显示 `--`。

## 主题和天气

- **右键 → 画面主题**：星海月夜、橘子落日、翡翠极光、樱花微风。选择「跟随本机时间」后，凌晨显示极光，05:00 切到樱花，16:00 切到落日，19:00 切到月夜。
- **右键 → 当地天气 → 设置城市**：输入城市名（如 `杭州`）或 `纬度,经度`（如 `30.29,120.16`）。城市名取搜索首个结果，同名城市建议用坐标。时钟始终使用本机时间。
- 天气图标与摄氏气温显示在时钟旁。可在「当地天气」菜单中查看天气文字、立即刷新，或只关闭画面联动。天气预览持续 30 秒，期间隐藏实况温度；预览无需联网。
- 天气默认关闭。地点保存在本机，设置后通过 HTTPS 向 [Open-Meteo](https://open-meteo.com/) 查询城市坐标和当前天气，每 15 分钟刷新。数据为气象模型估算，可能与窗外有时间或位置偏差。刷新失败时保留上次读数并标黄点，超过 1 小时停止展示。选择「关闭天气并清除城市」可停止后续请求。

天气数据：[Open-Meteo](https://open-meteo.com/)（[CC BY 4.0](https://creativecommons.org/licenses/by/4.0/)，温度取整，天气代码转换为像素图标和动画）。地名数据来自 [GeoNames](https://www.geonames.org/)。使用公共接口请遵守 [Open-Meteo 服务条款](https://open-meteo.com/en/terms)。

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
