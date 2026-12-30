# AirPaper 固件、接线和烧录

[设计](../README.md) · [测试记录](testing.md) · [源码入口](../firmware/AirPaper/AirPaper.ino)

固件面向 **ESP32-S3-N16R8**，使用 16 MB Flash、8 MB 八线 PSRAM。只保留 SR-EPD37-480X720 的六色照片渲染流程。上电不清屏、不刷测试图，也不等待串口连接。

## 接线前

本工程选择 [SR 六色示例的 PCB20261113 引脚表](https://github.com/super-rocket/SR-EPD37-480X720/blob/15f78d486a2fe27e86e53b9d1e333ccc1d521dcf/software/examples/epd37-jd7601/components/epd37/board_pins.h)，控制器时序按 JD7601 示例实现。[厂商使用说明](https://github.com/super-rocket/SR-EPD37-480X720/blob/15f78d486a2fe27e86e53b9d1e333ccc1d521dcf/docs/guide_CN.md) 提醒，规格表中的名称是 IST7601。先核对实物、控制器和转接板。若手中只有普通 SPI 转接板，先确认其供电和使能电路，不要照搬额外的电源控制线。

| 信号 | ESP32-S3 GPIO | 功能 |
| --- | ---: | --- |
| BUSY | 4 | 低电平忙，高电平就绪 |
| CS / CS-M | 5 | 主片选，低有效 |
| CLK | 6 | SPI2，模式 0，2 MHz |
| DIN / MOSI | 7 | 数据输出 |
| RST | 15 | 复位，低有效 |
| D/C | 16 | 命令低，数据高 |
| CS-S | 17 | 工作时保持高 |
| PWR_N | 18 | 外部电源开关，低有效 |

采用带独立 D/C 的四线 SPI，BS0 置低，与开发板共地。USB 给开发板供电，屏幕使用匹配的供电和升压电路。**GPIO18 只能控制开关，不能给屏幕供电。** 不要把 USB 5 V 接到屏幕 VDD 或逻辑引脚。引脚常量在 [panel.cpp](../firmware/AirPaper/src/panel.cpp)。

## 写入现成固件

本次发布的 `AirPaper-ESP32S3-N16R8.bin` 是合并镜像，含启动程序、分区表、OTA 选择数据和应用。写入地址为 **0x0**。烧录会覆盖旧程序、分区表和此范围内的配置数据。使用空白开发板，或先备份已有内容。只适用于匹配的、未配置安全启动或 Flash 加密的开发板。

在装有 Python 3 的电脑上连接开发板的原生 USB 口。以下命令适用于 macOS 或 Linux。先用串口列表核对设备，再把示例端口改成实际值。

```bash
python3 -m venv .venv
source .venv/bin/activate
python3 -m pip install 'esptool==5.2.0'
python3 -m serial.tools.list_ports
PORT=/dev/cu.usbmodem101
python3 -m esptool --chip esp32s3 --port "$PORT" write-flash 0x0 AirPaper-ESP32S3-N16R8.bin
```

烧录后可用 `python3 -m serial.tools.miniterm "$PORT" 115200` 查看串口。若 USB 串口重新枚举，重新核对端口名。串口只输出状态，无需从电脑传照片。

## 从源码构建

在项目根目录执行。需要 Git、Python 3、Bash、Make 和 [Arduino CLI](https://arduino.github.io/arduino-cli/latest/installation/)。脚本也会查找 macOS Arduino IDE 内附的 CLI。首次安装 ESP32 核心需要联网。

```bash
bash tools/board.sh setup
make firmware
```

脚本使用 [Arduino-ESP32 3.3.8](https://github.com/espressif/arduino-esp32/tree/3.3.8) 和随包固定的 ESP32Drop 源码，在临时目录应用流式接收补丁。请勿直接替换成未修改的 ESP32Drop。编译后使用 `build/esp32s3/AirPaper-ESP32S3-N16R8.bin`。如需通过 Arduino CLI 构建并直接上传，可运行 `bash tools/board.sh flash "$PORT"`。此路径按各自偏移写入分段文件。

## 无屏调试

只有开发板时，完成上面的工具链安装后运行 `make firmware-debug`。调试版保留 AirDrop 接收、JPEG 解码、缩放和六色渲染，跳过屏幕 GPIO、SPI、DMA 和电源控制。它与正式版分别使用独立的构建目录。

按[烧录说明](#写入现成固件)核对板型、备份和端口后，可在项目根目录写入调试镜像并打开串口。

```bash
python3 -m esptool --chip esp32s3 --port "$PORT" write-flash 0x0 build/esp32s3-debug/AirPaper-ESP32S3-N16R8-debug.bin
python3 -m serial.tools.miniterm "$PORT" 115200
```

启动时串口输出 `mode=NO_PANEL`。投送一张基线 JPEG 后，查看尺寸、方向、日期、接收耗时、缓冲峰值和内存余量。`panel=SKIPPED frame_bytes=172800` 表示已生成整帧并跳过刷屏。`frame_crc32` 是 SPI 重排前整幅 4 位打包画面的 CRC-32，可用于对比相同输入。它不能验证实屏效果或下电时序。

仍然每次上电只接受一张有效照片。接屏验证前请换回 `make firmware` 生成的正式镜像。快速上传命令 `bash tools/board.sh flash "$PORT"` 始终构建并写入正式版。

## 换一张照片

1. 上电后，在 iPhone「照片」中选择一张，分享给「AirPaper」。接收使用「所有人」模式，附近其他人也可发送，建议在自己可控的环境里通电。
2. 设备只接受单幅基线 JPEG。若分享时收到的还是 HEIC 等格式，可在分享选项中选「兼容性最佳」重试。串口的 `ISO-BMFF` 表示检测到这类容器的标记，不能据此确定具体编码。
3. 手机显示发送完成后，等待屏幕完整刷新。调试时以串口 `panel=ASLEEP` 确认驱动流程已完成。若报 `panel=ERROR`，检查 BUSY、电源和接线。该次上电不会重复刷屏。实际拔线时间需接屏测定。
4. 拔线后继续展示。换下一张需要重新上电。

以收到 `/Upload` 请求头并开始接收正文为一次投送的起点。上电满 600 秒，拒绝新请求。此前开始的传输可跨过截止时间。无效传输在原窗口内可重试。成功后停止接受新照片，不回收并重启无线栈。

## 数据处理边界

- 单张 JPEG 最多 32 MiB，归档最多 36 MiB，HTTP 正文最多 37 MiB。最长边 16,384 像素，最多 64,000,000 像素。文件边界严格，EOI 后仍有附加图像或数据时拒绝。
- 上传使用 10 秒套接字空闲超时和 30 分钟传输上限。它们独立于 10 分钟接收窗口。上述数值是工程初值，需据真机结果调整。
- 归档允许目录和 AppleDouble 附件。文件按字节识别，读取 EXIF 方向和原始拍摄日期。只对等比缩放后的照片使用 Natural 六色渲染。白边和日期直接写入最终画面。
- 收包、归档、解码任一步失败均不启动屏幕。全刷已开始后若发生断电、驱动异常或 BUSY 超时，软件无法保证恢复原图。
