# 在电脑上验证 AirPaper

[首页](../README.md) · [样机验收](validation.md) · [测试报告](reports/)

在仓库根目录运行。需要 GNU Make、C11/C++17 编译器、Git、zlib 开发文件、Python 3.9+ 和 Pillow 10.2+。主机模拟不需要开发板。

```bash
python3 -m venv .venv
source .venv/bin/activate
python3 -m pip install 'Pillow>=10.2'
make -j4 test
make -j4 sanitize
python3 tests/integration/build_test.py
```

## 默认覆盖

| 目录 | 检查什么 |
| --- | --- |
| [unit](../tests/unit/) | cpio 分段与截断、JPEG 方向、日期、GPS、离线地名匹配、大图、六色排版、SPI 每个字节、BUSY 和故障清理 |
| [integration](../tests/integration/) | 从封包到刷屏的双线程流程，传输中断、跨 600 秒、失败重试与一次更新。固定样本分别走预览和无屏启动流程 |
| [board](../tests/board/) | 编译真实 .ino 和 app，模拟分配、启动、GPIO、SPI 和时钟。检查正式版启动和清理后的空闲电平、GPIO18 未被使用，以及无屏版不操作屏幕引脚、接收计数和连续内存统计。独立点屏版测试命令分段、无效输入、整帧图案、失败后锁定与单次刷新 |
| [support](../tests/support/) | 总线记录器、主机解压适配和输入生成器 |
| [fixtures](../tests/fixtures/) | 固定输入、逐像素预览和整帧 CRC32。出现差异应先查看失败矩形或帧摘要 |

`make sanitize` 在独立目录运行相同用例，开启 ASan 和 UBSan，未启用内存泄漏检测。单独运行的构建回归会在临时副本里模拟嵌套仓库、两个 Make 进程并行、头文件与补丁更新、损坏补丁和缓存恢复。不会修改工作树。

## 预览自己的照片

```bash
make preview IMAGE=tests/fixtures/location.jpg
```

将输入换成基线 JPEG 路径即可。输出为 `build/host/preview.ppm`。同一图像在电脑预览和目标固件中共用解码器与渲染器。预览调色板只模拟颜色。要比较同一文件的整帧摘要，请看[无屏调试](firmware.md#无屏调试)。

## 扩展验证

以下两项可单独运行。第一项增加 JPEG 随机变异次数。第二项通过固定的 SR 源码对照照片区的 Natural 六色结果，仅在电脑端编译。

```bash
AIRPAPER_MUTATIONS=5000 make -j4 sanitize
git clone https://github.com/super-rocket/SR-EPD37-480X720.git .work/reference
git -C .work/reference checkout --detach 15f78d486a2fe27e86e53b9d1e333ccc1d521dcf
make reference SR=.work/reference
```

[构建工作流](../.github/workflows/firmware.yml)还会交叉编译正式、无屏和独立点屏固件，检查分区、镜像校验值和地址。运行结果不能证明 iPhone 能发现设备、板卡电源足够或屏幕实际完成了刷新。

## 文档与交付文件

运行 `python3 tests/integration/docs_test.py` 验证本地链接、页内引用、SVG 格式，以及固件 GPIO 与接线表、模块原理图、彩色焊接图的对应。该检查覆盖六路屏幕信号及原理图上的辅助片选 GPIO17，还检查 GPIO18 未分配及三张接线图保留 3V3、VCC 和 GND 标记。它无法识别到货板的物理针序。

用 Node.js 18+ 运行 `node tests/integration/fit_check_test.js` 核对[尺寸初筛表](../hardware/enclosure/fit-check.html)的名义值、越界和风险提示。

运行 `python3 hardware/enclosure/source/print_pack.py` 打包前框和背盖，再解包比对每个文件。需要重建几何时，请按[外壳复验](../hardware/enclosure/README.md#改尺寸与复验)另装 CAD 依赖。CI 的打印包检验只检查已提交的交付文件。
