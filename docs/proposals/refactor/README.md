# AirPaper 重构提案

2026-12-30 · 评审基线 `b11bf2b` · 待评审，尚未改动固件、构建或现有文档

**建议保留现有图像算法和 Arduino 工程。先修复增量构建和启动状态，再分离共享内存、显示驱动与接收流程。** 目前最大的未知数是实际 iPhone 投送、屏幕供电和断电留图。建议在大范围移动文件前，用同一台样机记录一轮基线。

![AirPaper 外观概念渲染，暖白色窄框和背撑，屏幕沿用金毛照片与拍摄日期](concept.png)

*外观探索。以仓库的金毛示意图为参考。暖白外壳、厚度、背撑、侧面 USB-C 均为设计假设，尺寸与色彩以样机为准。*

## 01 现状与优先级

**值得保留的部分。** 自有固件只有 1,174 行（入口及 `src` 第一层的头文件、实现，含注释与空行）。它已把单张基线 JPEG 处理成可直接送屏的帧。大图处理有明确的内存上限，接收和显示之间有完整性检查，`PanelBus` 允许在电脑上检查每个 SPI 字节。现有测试可以作为重构的验收依据。

| 本次复测 | 结果 | 能说明什么 |
| --- | --- | --- |
| `make -j4 test` | 通过 | 48 项传输检查、8 个 EXIF 方向、6 个模拟启动场景、74 个模拟 I/O 故障位置 |
| 大图端到端 | 通过 | 11,364,258 B 合成 JPEG 经 65,536 B 环形缓冲，模拟发送 172,800 B 像素数据 |
| `make -j4 sanitize` | 通过 | 默认主机用例在 ASan、UBSan 下通过，未启用泄漏检测和额外随机变异 |
| `make reference` | 通过 | 对照 [SR 固定版本](https://github.com/super-rocket/SR-EPD37-480X720/tree/15f78d486a2fe27e86e53b9d1e333ccc1d521dcf/software/examples/epd37-jd7601/components/image_style)，5 组 432 × 576 照片区逐字节一致 |

在临时副本上复测，环境为 macOS arm64、Apple Clang 21、GNU Make 3.81、Python 3.9.6、Pillow 11.3.0。本机缺少 Arduino CLI 和 ESP32 核心，本次未重新交叉编译或烧录。[历史构建记录](../../testing.md)与本轮结果分开看。无线发现、TLS 连接、真实 GPIO、供电、刷新和拔线等待时间仍待实测。

### 两个能稳定复现的问题

**P0 · 启动失败时，主循环与接收回调的状态矛盾。** [AirPaper.ino 第 45–51 行](../../../firmware/AirPaper/AirPaper.ino#L45-L51) 在无线服务启动前绑定实例。启动失败后主循环不会再消费数据，[hooks.cpp 第 10–19 行](../../../firmware/AirPaper/src/hooks.cpp#L10-L19) 的回调仍能访问空闲实例。在 [启动模拟第 110 行](../../../tests/board/smoke.cpp#L110) 返回前依次记录两个回调，得到以下结果。

| 模拟故障 | available() | open() | 屏幕操作次数 |
| --- | --- | --- | --- |
| PSRAM 分配失败 | false | false | 0 |
| awdl_begin 失败 | true | true | 0 |
| ad_begin 失败 | true | true | 0 |

观察仅覆盖本地回调，无法推断手机仍能发现设备。保留先绑定的顺序，增加默认关闭的原子就绪标记。主循环拿到接收器且两个启动函数都成功后才开放。启动中及上述三种失败下，两个入口都必须返回 false。测试改为断言公开行为，减少对全局指针的依赖。

**P0 · 更新依赖后，测试有可能还在运行旧程序。** 在已经编译过的副本中，只给 `ad_pack.h` 和 `ad_serve.h` 追加注释，再构建 `board_test`、`drop_test`、`pipeline_test`。补丁副本已更新，三个二进制的时间戳均未变化。[Makefile 第 48–52、69 行](../../../Makefile#L48-L70) 把 prepare 放在竖线之后，只保证构建顺序。[prepare.sh](../../../tools/prepare.sh#L6-L12) 还会删除并重建共用目录，多个构建并行时有互相干扰的风险。

建议为上游文件清单与内容、补丁和准备脚本生成同一个版本标识。在独立临时目录验证补丁再发布到按版本区分的目录，让测试目标通过普通依赖追踪完成标记。主机、sanitizer 和固件入口选择同一份不可变输入。无改动的第二次构建不应重编，修改上游头文件要触发相关目标重编。

### 紧接着处理的三处耦合

| 现有位置 | 修改成本 | 建议 |
| --- | --- | --- |
| [receiver.h 第 14–20 行](../../../firmware/AirPaper/src/receiver.h#L14-L20) | 渲染与电脑预览为使用 Storage 引入接收器、互斥锁和条件变量 | 将内存所有权放入 workspace.h，解码与渲染分别拿到需要的缓冲区 |
| [panel.cpp 第 17–201 行](../../../firmware/AirPaper/src/panel.cpp#L17-L201) | 控制器命令、像素重排和 ESP32 总线、电源在同一文件，错误最终只剩 ERROR | 沿现有 PanelBus 分文件，记录首个失败阶段及独立的清理结果 |
| [render.cpp 第 30–46、105 行](../../../firmware/AirPaper/src/render.cpp#L30-L105) | 画面边距被入口和 [预览工具](../../../tools/preview.cpp#L37-L38) 重复写死，日期位置用独立数字维护 | layout.h 统一坐标和换算，保留独立的预期像素测试 |

## 02 从投送到显示

![数据流与失败分支](pipeline.svg)

**先确定何时还能重试。** [Receiver::poll](../../../firmware/AirPaper/src/receiver.cpp#L87-L130) 在返回照片前就将状态从 Ready 改为 Spent。此时已经用完本次上电的换图机会。后续渲染与刷屏才开始。手机提示已发送不能作为拔线依据。

| 事件 | 预期行为 |
| --- | --- |
| 599 秒发起，601 秒完成 | 允许完成。满 600 秒后拒绝新请求，正在进行的传输另有 30 分钟上限 |
| 截断、超限、解码失败、重复照片 | 不启动屏幕。接收与解码双方结束后，仅在原窗口内允许重试 |
| 已取图，SPI 或 BUSY 出错 | 仍尝试释放总线和关闭屏幕电源。记录失败阶段，本次上电不重刷。全刷开始后无法保证原图 |
| 正常显示 | 等待 BUSY 先低后高，再执行下电、休眠、释放。用串口 panel=ASLEEP 标记软件流程完成 |

保留 HTTP 正文 37 MiB、归档 36 MiB、单幅 JPEG 32 MiB、长边 16,384 像素、总像素 6,400 万的现有限制。不要把限制挪到所有字节接收完之后。接收窗口仍从上电算起，失败不续期。沿用“所有人”模式，首页明确提示附近其他人也能发送。

### 内存与任务边界

- **TLS 任务**负责上传、解包、cpio 和写入。**Arduino loop** 在 poll 中读缓冲并解码。写满等待、读空等待、取消唤醒和双方结束后复用都要保持。先不引入第三个任务。
- **固定工作区**由 64 KiB 环形缓冲、729 KiB RGB888 照片区和 168.75 KiB 打包帧组成，合计 984,832 B。保留尺寸断言、对齐要求和扩散误差区可放入环形缓冲的断言。
- **额外开销**包括 8,192 B JPEG 解码池、最多 65,527 B 的 EXIF 临时数据、2,880 B 内部 DMA 块及无线协议栈等。阶段不同，峰值要记录运行时 RAM 与 PSRAM 最低余量。

## 03 代码与目录

保留 `firmware/AirPaper/AirPaper.ino`、Make 命令、ESP32-S3 配置和现有镜像名。目录按变更原因分组。只有一个目标板，先使用一份板级配置。继续用现有的 C 回调和 PanelBus，保持现有的接口数量。

```text
AirPaper/
├── README.md
├── Makefile
├── .github/workflows/firmware.yml
├── firmware/AirPaper/
│   ├── AirPaper.ino                # 只转发 setup 与 loop
│   └── src/
│       ├── app/                    # 启动、就绪、取图、日志与诊断
│       ├── core/                   # types.h、layout.h、workspace.h
│       ├── receive/                # hooks、receiver、archive
│       ├── image/                  # jpeg、render
│       ├── display/                # PanelBus、时序、列重排
│       ├── board/                  # pcb20261113.h、ESP32 SPI 与电源
│       └── tjpgd/                  # 先原位保留配置、修改和许可
├── tests/
│   ├── unit/                       # archive、jpeg、render、panel
│   ├── integration/                # drop、pipeline、Natural 参考比对
│   ├── board/                      # 模拟 Arduino 入口及 IDF 外设
│   ├── support/                    # fake_panel、drop_host、样本生成器
│   └── fixtures/                   # 固定 JPEG、帧摘要与来源
├── tools/                          # 保留 board.sh 等四个现有入口
├── third_party/                    # 固定版本、来源、许可
├── patches/                        # ESP32Drop 流式接收补丁
└── docs/                           # 用户指南、原理、实测与提案
```

### 文件怎么拆

1. **先拆共享定义。** 从 types.h 分离版式，从 receiver.h 移出 Storage 和 RingSize。由应用持有一块 PSRAM。render 接收 Photo、帧视图和已释放的临时区。预览显式引用单图上限，去掉对 receiver.h 的间接依赖。生产代码共用坐标，测试保留独立常量。
2. **沿现有接口拆屏幕。** 把 panel.cpp 的时序与转置放入 display，SpiPanel、DMA、引脚和开关放入 board。协议层只认识 PanelBus。返回值可在内部带上启动、写帧、等待忙、等待就绪、休眠及清理阶段，串口继续兼容 ASLEEP / ERROR。
3. **收拢启动与生命周期。** 把 setup、loop 中的行为移到 app，保留 .ino 入口和现有 C 函数名。Receiver 继续负责单个会话。先保留它的 6 态同步逻辑，补足并发取消用例后再决定是否单独抽出字节管道。
4. **最后移动文件。** 每次只移动一组文件，单独提交纯改名。同步更新显式源清单、C/C++ 编译依赖文件、相对 include、测试脚本导入及文档链接。[板级测试](../../../tests/board/smoke.cpp#L3) 直接包含 .ino，迁移后只编译一次入口。保留 C11、C++17 和 `-ffp-contract=off`。

**第三方边界。** 当前 [ESP32Drop 补丁](../../../patches/esp32drop-stream.patch) 触及 4 个文件，新增 268 行、删除 726 行。保留上游原件和补丁分离的方式，记录版本、修改动机和回调约定。等结构稳定后单独评估升级。[TJpgDec](../../../firmware/AirPaper/src/tjpgd/README.md) 有本地配置和改动，迁移时保留来源与许可，避免同时更换解码器。

## 04 接线与样机

![PCB20261113 固件逻辑接线图，GPIO18 仅控制外部电源开关](wiring.svg)

**只表示固件信号关系。** 已核对 [本项目 panel.cpp](../../../firmware/AirPaper/src/panel.cpp#L108-L171)、[SR 六色示例引脚表](https://github.com/super-rocket/SR-EPD37-480X720/blob/15f78d486a2fe27e86e53b9d1e333ccc1d521dcf/software/examples/epd37-jd7601/components/epd37/board_pins.h)和[使用说明](https://github.com/super-rocket/SR-EPD37-480X720/blob/15f78d486a2fe27e86e53b9d1e333ccc1d521dcf/docs/guide_CN.md)。厂商的基础点屏例程使用另一套引脚。未确定开发板和转接板实物版本前，不能把这张图当成排针位置图或电源原理图。

| ESP32-S3 | 驱动侧 | 方向与用途 |
| --- | --- | --- |
| GPIO 4 | BUSY | 输入，低忙、高就绪 |
| GPIO 5 | CS / CS-M | 输出，主片选低有效 |
| GPIO 6 | CLK | 输出，SPI2，模式 0，2 MHz |
| GPIO 7 | DIN / MOSI | 输出，无 MISO |
| GPIO 15 | RST | 输出，低电平复位 |
| GPIO 16 | D/C | 输出，命令低、数据高 |
| GPIO 17 | CS-S | 输出，工作时保持高 |
| GPIO 18 | PWR_N | 输出，低使能，仅控制外部电源开关 |
| GND | GND | 共地。四线 SPI 要求驱动侧 BS0 置低 |

### 有三件事会影响产品设计

1. **先核实硬件。** [SR 使用说明](https://github.com/super-rocket/SR-EPD37-480X720/blob/15f78d486a2fe27e86e53b9d1e333ccc1d521dcf/docs/guide_CN.md) 提到规格表用 IST7601、示例用 JD7601。核对实际控制器、排线、逻辑电平、开关和升压电路。屏幕由匹配的电路供电，GPIO18 不能供电，USB 5 V 不得直连屏幕 VDD 或逻辑脚。
2. **实测能否长期展示。** [厂商建议](https://github.com/super-rocket/SR-EPD37-480X720/blob/15f78d486a2fe27e86e53b9d1e333ccc1d521dcf/docs/guide_CN.md)每 24 小时刷新一次。先向供应方确认适用条件，记录断电前、24 小时和目标展示时长的对照照片、环境与残影。保留“刷新后拔线”的体验目标，确认前不承诺长期画质，也先不加电池或定时刷新。
3. **先测再定外壳。** 记录开发板和驱动板外廓、屏幕可视区与总厚度、排线弯折空间、USB 插拔方向和支架稳定性。24 px 与 120 px 白边均由屏幕绘制。外壳只需避让可视区，无需再做一层宽下巴。

## 05 画面与回归

同一张 96 × 72 四色样本，经当前固件共用的 JPEG 解码、排版和六色渲染程序输出。左图按 EXIF 方向 6 旋转，中图保持横向，右图去掉日期信息。整屏均为 480 × 720。

| 旋转为竖图 | 原始横图 | 无日期 |
| --- | --- | --- |
| ![竖图与日期](portrait.png) | ![横图上下留白](landscape.png) | ![横图且日期区为空](no-date.png) |
| 432 × 576 · (24, 24) | 432 × 324 · (24, 150) | 432 × 324 · (24, 150) |

照片区固定为 432 × 576，居中等比缩放。上、左、右各留 24 px，下方 120 px。日期中心为 (240, 660)，只使用有效的 DateTimeOriginal。**示意图与测试基准要分开。** 同为 2026.08.16，[原金毛图](../../images/golden-retriever.png) 的日期墨迹横跨 x=166…314，当前程序输出为 x=162…317。两者都居中，但不能用前者判定逐像素回归。

建议随测试保存有明确来源的固定 JPEG 与预期 4 bpp 帧摘要。固定编码后的输入字节，避免 Pillow 版本改变 JPEG。对比逻辑帧、SPI 线序和可视预览，分别定位渲染、转置和调色板问题。上表 PNG 来自 [jpeg_test.py](../../../tests/jpeg_test.py) 的 quadrants、jpeg、exif 和 [preview.cpp](../../../tools/preview.cpp)，日期设为 2026-08-16 14:20:00，转换前后已核对 RGB 字节。屏幕颜色仍需在环境光下比较。

## 06 文档与发布

首页分为三部分。先用一张图说明产品和实测状态，再写插线、投送、等待、拔线的步骤，最后按读者意图链接到下表。保留“所有人”接收、单张基线 JPEG、10 分钟窗口及尚待实测的拔线时长。首页不重复接线表与长验收清单。

| 去向 | 负责回答的问题 | 由哪里迁入 |
| --- | --- | --- |
| `docs/hardware.md` | 具体是哪块板、怎样接线、哪些值还未测 | firmware.md 接线段、README 硬件表、新接线图 |
| `docs/firmware.md` | 怎样烧录、构建、排查串口状态 | 原路径保留，补充诊断构建与镜像对应关系 |
| `docs/image-processing.md` | 接收、缩图、抖动如何共享内存 | 原文保留，配流程图、时限与失败分支 |
| `docs/testing.md` | 如何在电脑上复现各类测试 | 保留复现命令，区分默认 CI 和可选扩展 |
| `docs/validation.md` | 样机怎样才算通过 | 合并首页、算法文档和测试文档里的实机清单 |
| `docs/reports/` | 哪个版本在哪块板上测过 | 归档历史记录，每次报告附工具版本、原始读数与未测项 |

**版本与产物要能对应。** [旧报告](../../testing.md) 标注的 [cd6dd42](https://github.com/XinShuoWang/AirPaper/tree/cd6dd4254bb4e3bbb6586c3152effe9f18cc330e) 仅含设计资料，无法单凭它找回构建源码。保留原记录并标清这一点。[当前工作流](../../../.github/workflows/firmware.yml) 上传合并镜像。建议一起上传实际提交号、FQBN、工具链与依赖版本、文件大小、SHA-256 及测试结果，下载链接明确指向对应产物。

**自动化边界。** 每次拉取请求运行主机、sanitizer、固定帧、目标板编译与镜像检查。把厂商参考比对和 [额外变异测试](../../../tests/jpeg_test.py#L105-L112) 放到定期或手动任务。默认 CI 没有设置变异次数。将 GPIO 定义集中到板级头文件，文档校验对照接线表和图，另保留独立的板级断言。文档迁移时保留原相对路径入口，并校验本地链接。

## 07 实施与验收

| 顺序 | 每批只解决一个问题 | 合并条件 |
| --- | --- | --- |
| 01 · 构建可信 | 修复补丁准备和依赖追踪，保存固定 JPEG 与预期输出 | 全新、增量、并行构建一致。改上游头后相关测试重编，无变更不重编 |
| 02 · 启动一致 | 加就绪标记及启动失败断言。另设仅接收诊断构建，默认固件行为不变 | 三种启动失败均拒收。诊断版成功生成帧且屏幕 GPIO、SPI 调用为零 |
| 03 · 拆共享定义 | 分离版式、工作区和渲染依赖 | 预览不包含接收器头，固定帧逐字节一致，工作区仍为 984,832 B |
| 04 · 拆显示驱动 | 分离协议、总线和引脚，记录失败与清理阶段 | 172,800 B 线序一致，74 个故障位置、BUSY 卡高和卡低、清理失败均覆盖 |
| 05 · 迁移目录 | 提取 app，分组接收、图像和测试，补充新路径依赖 | 599/600 秒边界、跨窗完成、中断重试与一次取图不变。全量编译、参考比对通过 |
| 06 · 文档与发布 | 更新首页、指南、产物记录和样机报告 | 链接、图表、固件配置一致。未验证的项目仍标为待测 |

**样机验证与第 02 批并行启动。** [大图说明](../../image-processing.md) 建议先做裸板验证，但 [入口第 79–81 行](../../../firmware/AirPaper/AirPaper.ino#L79-L81) 在生成画面后会直接驱动屏幕。诊断版应保留解码和渲染，跳过 present()，并输出帧摘要，使用单独的镜像名称。先用诊断版验证 iPhone 发现与格式，记录“自动”和“兼容性最佳”收到的编码、字节、耗时、环形缓冲峰值和内存余量。确认板卡后用正式版测六色色条、四角标记、BUSY 时序、下电、峰值电流和断电留图。拿同一块板、同一组输入在目录迁移后复测。没有样机时可继续主机层拆分，发布状态维持待实测。

**回退方式。** 每批独立提交，将机械移动与行为调整分开。若输出字节、超时或内存预算出现意外变化，先退回上一批通过的版本，保留触发用例，再定位差异。第一轮不升级 ESP32Drop、不引入新图像格式、不改变无线窗口，也不把概念外壳定成生产图。

<details>
<summary>外观图来源与生成提示词</summary>

内置 ImageGen 生成，参考 [golden-retriever.png](../../images/golden-retriever.png)。下面的外形与厚度只用于视觉探索。

```text
Use case: product-mockup
Create a photorealistic, considered industrial design hero photograph for a Chinese engineering design proposal for AirPaper, a tiny unplugged portrait electronic paper photo print. Input image 1 is the entire e-paper display bitmap to reproduce faithfully on the device. Preserve its dog, colorful coastline, grainy 6-color printed dithering and the exact white margins and tiny single date 2026.08.16 centered in the wider white band below the picture. No additional writing. The visible display is portrait with width to height ratio precisely 2:3, with a 3:4 photo inset slightly from top, left, right; the bottom margin is 1/6 of the screen height. Outside that screen is only a very slim warm porcelain white matte molded enclosure with a continuous gently radiused edge, slim seam and realistic 12mm depth. Object is pocket sized. No obvious thick frame or second mat. Freestanding with a subtly visible simple folding rear foot. A single tiny recessed unoccupied USB-C port on the visible side near the bottom. No battery, no cords, no branding, no icons, no buttons, no LEDs, no other devices.
Horizontal 3:2 editorial product photograph, slightly above tabletop height, almost front-on three-quarter angle so we see one side and all four corners of the single device. The product stands upright on a pale warm grey matte travertine surface in a spare daylight studio. Product centered, occupying about 78 percent of image height, sharp focus on the matte display, soft physical shadows cast down to right, subtle angled bar of warm sunlight in background, gentle wood tone in distance. Restrained Japanese industrial design. Screen is matte like coarse ink on paper, no glow, soft six-color dots, date is black on off-white. Elegant, calm. No decorative objects. Do not crop the device or add text outside the display.
```

</details>
