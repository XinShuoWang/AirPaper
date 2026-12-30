# 接线与装配

[项目首页](../README.md) · [彩色焊接图](../hardware/wiring/soldering.svg) · [模块原理图](../hardware/wiring/schematic.svg) · [壳内走线图](../hardware/wiring/routing.svg) · [外壳模型](../hardware/enclosure/) · [构建与烧录](firmware.md)

**优先从开发板的 3V3 和 GND 给转接板供电。** 前提是实板确认接受 3.3 V、针序已核实，且开发板稳压器有足够余量。未确认时将两根 VCC 分别绝缘，断开整组屏板线束，使用[无屏调试版](firmware.md#无屏调试)。正式固件启动就会驱动信号脚，不要只接信号而让屏板缺电。

## 先认板

| 对象 | 已有依据 | 装配前还需确认 |
| --- | --- | --- |
| 主控 | 商品图为 ESP32-S3-N16R8，16 MB Flash、8 MB PSRAM，双 USB-C，未焊排针。板身标注 57.15 × 27.94 mm | 商品页提示手测误差 0.5–1 mm，天线座版本随机。量天线伸出量、两个插座位置和整板高度，分清原生 USB 与串口桥 |
| 屏板 | 商品图上 U1 旁可辨认 GND、BUSY、CLK、SDA、RST、CS、DC、两个 VCC。版本字样疑似 V2026/10/28 | 拍下到货板正反面与插头方向，对照同版本原理图。核实端子总数、未标端子、输入电压、峰值电流与升压电路 |
| 屏幕 | 设计参考 SR-EPD37-480X720、T037A02 六色 E6，竖放 480 × 720 | 确认屏幕料号、控制器、刷新命令、排线和转接板与参考资料相符 |
| 固件 | 沿用 [PCB20261113 六色示例](https://github.com/super-rocket/SR-EPD37-480X720/blob/15f78d486a2fe27e86e53b9d1e333ccc1d521dcf/software/examples/epd37-jd7601/components/epd37/board_pins.h) 的信号引脚，GPIO18 空闲 | 对照[本项目板级定义](../firmware/AirPaper/src/board/pcb20261113.h)与到货板。基础点屏示例使用另一套 GPIO |

**版本之间不能直接套针号。** [SR 焊接版 v20261209 原理图](https://github.com/super-rocket/SR-EPD37-480X720/blob/15f78d486a2fe27e86e53b9d1e333ccc1d521dcf/hardware/README.md)中，U1 的 1 脚接 GND，6 脚是 DC，7 脚为空，8 脚是 CS，9、10 脚同接 `EPD_3V3`。该版两根电源线接同一路 3.3 V。商品图的 DC、CS 位置及空脚标注与它有差异，须按实板确认。下图按信号名展开，**不代表插头的物理顺序**。

## 01 · 按丝印接线

![屏板 U1 六路信号与共地对应双 USB-C 主控焊孔，两个 VCC 需核对版本后接线](../hardware/wiring/soldering.svg)

在主控元件面朝上、天线朝上、USB-C 朝下时，商品图中这些 GPIO 集中在左排。用万用表在**断电**状态下逐根找出线束另一端，按信号名贴签。图中颜色供自配线束时选用。原配线束可能完全不同。

| U1 丝印或外部端子 | 主控焊孔 | 建议线色 | 信号方向与用途 |
| --- | --- | --- | --- |
| GND | GND | 黑 | 开发板与转接板共地 |
| BUSY | GPIO4 | 蓝 | 屏板 → 主控。固件按低忙、高就绪处理，极性待核 |
| CLK | GPIO6 | 黄 | 主控 → 屏板，SPI2 时钟，模式 0，2 MHz |
| SDA | GPIO7 | 绿 | 主控 → 屏板，按 SPI 的 DIN / MOSI 使用，无 MISO |
| RST | GPIO15 | 粉 | 主控 → 屏板，低电平复位。避开主控自身的 RST 焊孔 |
| CS | GPIO5 | 靛 | 主控 → 屏板，CS-M 低有效 |
| DC | GPIO16 | 橙 | 主控 → 屏板，低电平发命令，高电平发数据 |
| 商品图未见 CS-S | GPIO17 | 留空 | 固件工作时拉高。仅在实板明确有辅助片选时核对其用途 |
| VCC、VCC | 3V3（核准后） | 红 | 仅当两脚均为 3.3 V 输入且板载稳压余量充足时，接同一路 3V3。未确认时分别绝缘 |

保留原装 FPC 焊点。主控未焊排针时可将已确认的线束焊在对应通孔。先试走线再裁长，使用绝缘套管并固定线束，避免拉力落在焊点上。焊完复测每根线的两端及相邻焊孔，确认没有桥连。

## 02 · 供电与刷新

![四线 SPI、BUSY 与共地，开发板 3V3 经版本和电流余量核对后供电](../hardware/wiring/schematic.svg)

接线确认后，USB 插入期间开发板和转接板共用稳压电源。**3V3 指开发板标有 3V3 的电源焊孔。不要用 GPIO 或 USB 5 V 给 3.3 V 屏板供电。** 查实板稳压器型号、散热条件及可供外设使用的电流。核对无线工作与屏幕刷新叠加时的峰值、线束压降和稳压器温升。若余量不足，应先重新设计稳压支路和布局。

[乐鑫的电源设计建议](https://docs.espressif.com/projects/esp-hardware-design-guidelines/en/latest/esp32s3/schematic-checklist.html#power-supply)针对 ESP32-S3 本身，不能用来推算开发板还有多少电流可分给屏板。N16R8 描述存储配置，无法确定所购开发板的稳压器。屏幕规格书也未给出刷新电流，直供方案尚待实测。

- [SR 使用说明](https://github.com/super-rocket/SR-EPD37-480X720/blob/15f78d486a2fe27e86e53b9d1e333ccc1d521dcf/docs/guide_CN.md)列出两种控制器名称。屏幕规格表写 IST7601，固件沿用 JD7601 示例。核对兼容性后，确认 BS0 为低电平，使用独立 D/C 的四线 SPI。
- [T037A02 英文规格书](https://github.com/super-rocket/SR-EPD37-480X720/blob/15f78d486a2fe27e86e53b9d1e333ccc1d521dcf/docs/SR_T037A02_SR_EN.pdf)第 8 页指出 BUSY 极性的原始资料互相矛盾。第 11 页给出裸屏 VDD 工作范围 2.4–3.6 V，刷新电流未定。这里的 VDD 不能代替成品转接板 VCC 的输入规格。
- [板级驱动](../firmware/AirPaper/src/board/spi_panel.cpp)在正式版启动和释放 SPI 后都把 CS、CS-S、RST、D/C 置高，CLK 和 DIN 置低，BUSY 设为输入。上电至固件接管前也要确认 CS、RST 电平稳定。只在收到有效照片后复位并刷新屏幕。
- [刷新流程](../firmware/AirPaper/src/display/panel.cpp)等待 BUSY 由低回高，发送 `0x02 00` 关闭控制器驱动电压，等待就绪后发送 `0x07 A5` 请求深度休眠。此时转接板 VCC 仍有电，拔掉 USB 后整机才断电。

## 03 · 壳内走线与试装

![R1 后盖内侧，双 USB-C 朝左，主控天线朝右，翻面的转接板在下方，FPC 自屏幕底边回折](../hardware/wiring/routing.svg)

从正面移开前框和屏幕看向后盖。图中位置对应 [R1 参数模型](../hardware/enclosure/source/model.py)，线束仅示路径。**35 × 35 mm 转接板和 6 mm 天线伸出量是设计预留值**。通孔背面的焊锡、线径、插头护套和弯曲空间需试装验证。

1. 主控横放，双 USB-C 朝左，天线朝右。用 0.20 厚垫片模拟板底胶，先试放进四个挡角，按[装配顺序](../hardware/enclosure/README.md#装配顺序)从左侧套入双口。分别试插常用线缆，确认共窗没有挡住插头。线束从两板之间转向 U1，避开天线、磁件、加强筋和粘台。
2. 按商品图中的直焊排线结构，先接好转接板线束，再让转接板随排线翻到屏幕后方。U1 在上，元件朝后盖，FPC 焊区在下。先用等厚样带检查折回路径，向供应商确认最小弯曲半径，避免对玻璃和焊区施力。
3. [规格书](https://github.com/super-rocket/SR-EPD37-480X720/blob/15f78d486a2fe27e86e53b9d1e333ccc1d521dcf/docs/SR_T037A02_SR_EN.pdf)第 5–6 页给出的参考屏外形为 58 × 85.64 mm，有效区 51.60 × 77.04 mm，距左边 3.20 mm、上边 2.55 mm。不含 PF 的厚度为 0.85 ± 0.15 mm。FPC 伸出 20 ± 0.3 mm，端部宽 26 ± 0.1 mm，32 针间距 0.8 ± 0.03 mm。按到货屏幕重新量尺寸和偏移，再决定是否打印。
4. 四枚圆磁铁分上下两排，下排在 FPC 两侧。试合时检查线束、排线和焊点均未受压，转接板落在粘台上。安装磁铁后重新测试无线发现和大图接收。

## 首次通电

用[样机验收清单](validation.md)保存每轮结果。先完成无屏测试和电源核对，再接入正式固件与屏幕。

| 阶段 | 通过条件 | 记录内容 |
| --- | --- | --- |
| 只接主控 | 用无屏固件投送一张基线 JPEG，串口输出 `panel=SKIPPED frame_bytes=172800` | 板号、端口、CRC32、RAM / PSRAM 余量 |
| 确认电源 | 两根 VCC 定义、额定输入及逻辑电平已核准，板载稳压支路具备余量 | 板号、稳压器型号、实测电压和电流依据 |
| 首次全刷 | 使用正式固件，观察 BUSY 是否先低后高。确认照片方向、日期和六色正常，无异常复位 | 记录 BUSY 波形、屏板端最低电压、峰值电流、全刷耗时和休眠电流 |
| 拔线与复测 | 看到 `panel=ASLEEP` 并确认画面稳定后再拔线。再次插线可换图 | 记录画面稳定至可拔线的时间、重启次数及断电留图效果 |

出现 `panel=ERROR` 时保存 `stage` 和 `cleanup`，按[串口排查表](firmware.md#串口排查)定位后再试。全刷期间中断供电可能留下不完整画面。厂商[建议每 24 小时刷新](https://github.com/super-rocket/SR-EPD37-480X720/blob/15f78d486a2fe27e86e53b9d1e333ccc1d521dcf/docs/guide_CN.md)，本设计断电后没有定时刷新能力，长期展示效果仍需确认。
