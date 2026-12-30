# AirPaper R1 硬件

[物料与采购](BOM.md) · [接线和供电](../docs/hardware.md) · [外壳打样](enclosure/README.md) · [实机验收](../docs/validation.md)

R1 是一套 **68.4 × 96 × 11.8 mm 的暖白色薄卡试装设计**。屏幕嵌在前框内，左侧长窗露出两个 USB-C 口。[背盖内侧](../docs/assets/renders/inside.png)有四个圆磁铁槽，两块板各用四个带三角筋的 L 形挡角定位。背面平整，前后壳采用胶粘。没有支架、电池和外露紧固件。

![前框、屏幕、两块板与背盖的相对位置](enclosure/drawings/assembly.svg)

| 要做的事 | 对应文件 |
| --- | --- |
| 核对焊孔与丝印 | [彩色焊接图](wiring/soldering.svg) · [模块原理图](wiring/schematic.svg) |
| 核对双 USB 开口、玻璃和转接板 | [外形尺寸](enclosure/drawings/dimensions.svg) · [剖面与堆叠](enclosure/drawings/section.svg) |
| 固定主控和屏幕转接板 | [挡角、粘台与加强筋剖面](enclosure/drawings/stops.svg) · [试装顺序](enclosure/README.md#装配顺序) |
| 试排线和磁件 | [壳内走线图](wiring/routing.svg) · [装配 STEP](enclosure/step/assembly.step) |
| 询价或制作一套样件 | [下单说明](enclosure/ORDER.txt) · [单件 STEP](enclosure/step/) · [单件 STL](enclosure/stl/) |

**先看[采购与送印前检查](../docs/preflight.md)，量板后再打印。** 商品图只标了主控板身尺寸。转接板、插头、天线、磁吸力和排线弯曲半径都需核实。请先用纸板和等厚样带试排，按[复测表](enclosure/README.md#到货复测表)更新模型。

**屏板优先从开发板 3V3 和 GND 取电。** 先确认该批板的输入要求、端子定义和稳压余量，再执行[通电检查](../docs/hardware.md#首次通电)。未确认时两个 VCC 分别绝缘，断开屏板线束，用[无屏固件](../docs/firmware.md#无屏调试)验证接收和渲染。
