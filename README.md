# AirPaper

**一张能用 iPhone 隔空投送换照片的电子相纸。** 插上 USB，投送一张照片。设计目标是在刷新完成后拔掉线，让六色墨水屏继续展示照片、拍摄日期和地点。机身没有电池或支架。

![AirPaper 在桌面平放的概念图](docs/assets/renders/hero.png)

[下单前检查](docs/preflight.md)　·　[快速上手](#快速上手)　·　[硬件与接线](docs/hardware.md)　·　[固件与烧录](docs/firmware.md)　·　[打印外壳](hardware/enclosure/README.md)　·　[验证记录](docs/reports/2026-12-30-preflight.md)

> **当前进度**　主机回归和三种 ESP32-S3 镜像交叉编译通过。尚未实测投送、刷屏、断电展示及磁吸，生活场景是概念渲染。先用一块主控验证目标 iPhone，确认屏板版号、供电与排线后再买屏。R1 外壳先询价，量板后再试印。见[采购顺序和卖家询问模板](docs/preflight.md)。

## 一次上电，换一张照片

| 手持尺寸示意 | 背壳内置磁件的使用设想 |
| --- | --- |
| ![手持概念图](docs/assets/renders/hand.png) | ![冰箱磁吸概念图](docs/assets/renders/fridge.png) |

1. **插线。** 上电后有 10 分钟可以发起投送。接收模式为「所有人」，附近其他人也可以发送。
2. **投送。** 在 iPhone「照片」中选一张，通过隔空投送分享给 AirPaper。只接收单张基线 JPEG。若手机传来 HEIC 或渐进式 JPEG，可在分享选项里尝试「兼容性最佳」。
3. **等待。** 手机提示已发送时屏幕可能还在刷新。调试时等待串口 `panel=ASLEEP`，确认画面稳定。转接板在拔线前仍有供电，实际等待时长需实测。
4. **拔线。** 换图需重新上电。传输中断或解码失败不会触发刷屏，在原窗口内可以重试。取图后即使显示出错也不会再接收第二张。

照片只在内存中处理。画面按 EXIF 方向旋转并等比缩放，居中放入 432 × 576 的照片区。底部居中显示拍摄日期、红色定位图标和中文城市名。缺少日期或城市时，另一项单独居中，两项都没有则留白。

设备根据照片里的 GPS 离线匹配附近城市，不显示经纬度。若不想展示城市，请在分享时移除定位信息。[查看排版预览和城市匹配范围](docs/image-processing.md#底部的日期和地点)。

## 快速上手

| 你手边有什么 | 从这里开始 |
| --- | --- |
| 只有电脑 | 按[测试指南](docs/testing.md)准备工具，运行 `make preview IMAGE=tests/fixtures/location.jpg`，打开 `build/host/preview.ppm` |
| ESP32-S3-N16R8 开发板 | [安装工具链](docs/firmware.md#从源码构建)，运行 `make firmware-debug`，按[无屏调试](docs/firmware.md#无屏调试)检查接收与整帧 CRC32 |
| 开发板和墨水屏 | [核实转接板与电源](docs/hardware.md)，先做[独立点屏](docs/firmware.md#独立点屏)，再写入[正式固件](docs/firmware.md#写入现成固件) |

## 结构与制作

| 正面 | 平整背盖 | 分层装配 |
| --- | --- | --- |
| ![前框与屏幕](docs/assets/renders/front.png) | ![背盖](docs/assets/renders/back.png) | ![壳体与内部占位件](docs/assets/renders/exploded.png) |

| 部分 | R1 设计 |
| --- | --- |
| 主控 | ESP32-S3-N16R8，16 MB Flash、8 MB PSRAM。双 USB-C，直接焊线 |
| 显示 | 3.7 英寸六色墨水屏，480 × 720。四线 SPI，固件沿用 PCB20261113 六色示例映射 |
| 外壳 | 68.4 × 96 × 11.8 mm，暖白哑光光敏树脂。前框与背盖胶粘，双口共用侧窗 |
| 板件固定 | [背盖内侧](docs/assets/renders/inside.png)有 8 个 L 形挡角和 14 根[三角加强筋](hardware/enclosure/drawings/stops.svg)，两板各贴四片绝缘双面胶 |
| 磁吸 | 四枚 ⌀8 × 1 mm 圆磁铁，上排内收、下排分居排线两侧。保持力待实测 |

![双 USB-C 共同侧窗](docs/assets/renders/side.png)

前框、背盖和侧视图由模型直接渲染。爆炸图中的绿色块表示主控和屏幕转接板的预留空间。**送印前请先对照[复测表](hardware/enclosure/README.md#到货复测表)量板，并填写[尺寸初筛表](hardware/enclosure/fit-check.html)。** 确认开孔、板高、排线和打印公差后，从项目根目录运行 `python3 hardware/enclosure/source/print_pack.py`，得到单套询价包 `build/AirPaper-R1-fit-check.zip`。

[物料清单](hardware/BOM.md) · [焊接图](hardware/wiring/soldering.svg) · [原理图](hardware/wiring/schematic.svg) · [壳内走线](hardware/wiring/routing.svg) · [厚度对比](docs/assets/diagrams/thickness.svg) · [STEP](hardware/enclosure/step/) · [STL](hardware/enclosure/stl/) · [下单说明](hardware/enclosure/ORDER.txt)

## 深入了解

| 文档 | 内容 |
| --- | --- |
| [软件架构](docs/architecture.md) | 目录职责、回调、接收状态机和故障处理 |
| [图像处理](docs/image-processing.md) | 大图接收、共享内存、六色抖动与预览 |
| [自动化测试](docs/testing.md) · [样机验收](docs/validation.md) | 从主机复现到真实硬件的验证步骤 |
| [硬件设计](hardware/README.md) · [图像来源](docs/assets/renders/README.md) | 设计依据、装配和工程渲染的复现方法 |
| [组件来源与许可](third_party/README.md) · [重构记录](docs/proposals/refactor/README.md) | 上游来源、补丁和设计决策 |
