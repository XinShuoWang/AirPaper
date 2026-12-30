# AirPaper R1 硬件

[物料与采购](BOM.md) · [接线和供电](../docs/hardware.md) · [外壳打样](enclosure/README.md) · [实机验收](../docs/validation.md)

R1 是一套 **68.4 × 96 × 11.8 mm 的暖白色薄卡试装设计**。屏幕嵌在前框内，左侧长窗露出两个 USB-C 口。背盖平整，圆磁体和磁条均在壳内，前后壳采用胶粘。没有支架、电池和外露紧固件。

![前框、屏幕、两块板、开关与背盖的相对位置](enclosure/drawings/assembly.svg)

| 要做的事 | 对应文件 |
| --- | --- |
| 核对焊孔与丝印 | [彩色焊接图](wiring/soldering.svg) · [模块原理图](wiring/schematic.svg) |
| 核对双 USB 开口、玻璃和转接板 | [外形尺寸](enclosure/drawings/dimensions.svg) · [剖面与堆叠](enclosure/drawings/section.svg) |
| 试排线和磁件 | [壳内走线图](wiring/routing.svg) · [装配 STEP](enclosure/step/assembly.step) |
| 询价或制作一套样件 | [下单说明](enclosure/ORDER.txt) · [单件 STEP](enclosure/step/) · [单件 STL](enclosure/stl/) |

**先量板，再打印。** 商品图只标了主控板身尺寸。转接板、插头、天线、磁吸力和排线弯曲半径都需核实。请先用纸板和等厚样带试排，按[复测表](enclosure/README.md#到货复测表)更新模型。

**两个 VCC 保持绝缘，暂缓给屏板通电。** 供应商确认该批板的供电与端子定义后，再执行[通电检查](../docs/hardware.md#首次通电)。只有主控时可以先用[无屏固件](../docs/firmware.md#无屏调试)验证接收和渲染。
