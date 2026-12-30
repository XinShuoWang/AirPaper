# 从投送到刷屏

[首页](../README.md) · [固件](firmware.md) · [图像处理](image-processing.md) · [测试](testing.md)

AirPaper 在上电后接收一张照片。正式版启动时设置屏幕引脚的空闲电平。接收和解码可以并行，只有照片完整、归档解析成功且传输结束后，才启动 SPI 并复位、刷新屏幕。应用取走照片时已经用掉本次换图机会，刷屏结果不会重新打开接收窗口。

![应用调度、共享定义和板级接口](assets/diagrams/architecture.svg)

## 从哪里改

| 需要调整的内容 | 入口 | 维护约束 |
| --- | --- | --- |
| 上电、就绪、串口诊断 | [app](../firmware/AirPaper/src/app/) | Arduino 的 setup 和 loop 各转发一次。启动失败时所有接收入口保持关闭 |
| 时限、画面坐标、共享内存 | [core](../firmware/AirPaper/src/core/) | 改动后同时检查静态断言、测试中的独立期望与文档 |
| 回调、归档、生产者与消费者同步 | [receive](../firmware/AirPaper/src/receive/) | 保持 C 回调契约，收发双方都退出后才能复用缓冲 |
| EXIF、缩放、抖动、日期和地点 | [image](../firmware/AirPaper/src/image/) | 预览工具和固件调用同一实现，参见 [TJpgDec 配置](../firmware/AirPaper/src/tjpgd/README.md)和[地名表生成方式](../third_party/README.md#离线地名和字形) |
| 控制器命令、BUSY 超时、列重排 | [display](../firmware/AirPaper/src/display/) | 只通过 PanelBus 执行 I/O，可用主机模拟屏逐字节验证 |
| 引脚、SPI、DMA | [board](../firmware/AirPaper/src/board/) | [板级配置](../firmware/AirPaper/src/board/pcb20261113.h) 需要与实板版本、接线表和三张接线图一致 |

## 一张照片的生命周期

![两个任务通过环形缓冲交换 JPEG，结束后由应用取图](assets/diagrams/pipeline.svg)

1. 应用一次性分配 PSRAM 工作区，构造接收器。AWDL 启动、AirDrop 监听任务创建后才发布接收器指针。监听任务异步初始化，任务创建成功不代表手机已可发现设备。若监听器在启动期间回调，只会得到拒收结果。
2. TLS 任务是唯一的生产者。ESP32Drop 解包后分段调用 C 接口，归档解析器仅把目标 JPEG 送入 64 KiB 环形缓冲。写满时阻塞并等待空间。
3. Arduino 主循环是唯一的消费者。解码器从环形缓冲读取，区分短读、结束和取消。接收端收尾时唤醒解码器并等待它退出。两端都成功才提交照片。
4. 主循环取图、渲染和输出。正式版按列发送，调试版直接对整帧计算 CRC32。照片不落盘，成功后不再启动下一轮接收。

![成功路径与失败回退路径](assets/diagrams/states.svg)

状态描述接收会话。窗口是否过期单独按上电时间判断。第 599 秒开始的传输可越过第 600 秒，第 600 秒的新请求会被拒绝。上传期间另受 30 分钟传输上限约束。排队期间取消可以直接回到 Idle，开始解码后必须先经过 Decoded，防止两端同时改写同一缓冲区。

## 刷屏与清理

逻辑帧由左至右、从上到下存放。每个字节的高四位表示左侧像素。发送时按列从下往上重排，每次准备 8 列，共 60 个 2,880 字节的块。刷新命令发出后先检查 BUSY 能否拉低，再等它恢复高电平。这个假设需要在所用屏幕上核实。

输入无效时不启动总线。只要尝试过启动，即使中途失败也要调用清理逻辑。串口保留首个失败阶段，并单独报告清理结果。详见[串口排查](firmware.md#串口排查)。手机显示已发送只代表传输阶段结束。

## 依赖与构建

[第三方来源与许可](../third_party/README.md)和[本地补丁](../patches/esp32drop-stream.patch)分开维护。准备脚本根据上游文件、补丁和准备脚本内容计算版本，在临时目录应用补丁并校验，再原子地发布到 `.work/patched/<版本>/`。主机测试和目标板从同一版本读取源码。正式、无屏和独立点屏构建各有独立缓存及输出目录。[点屏入口](../firmware/AirPaper/src/app/panel_check.h)只在专用镜像中编入，跳过无线接收与照片处理，用串口手动触发一次全屏图案，复用相同的 SPI 驱动。
