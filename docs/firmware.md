# AirPaper 固件、接线和烧录

[设计](../README.md) · [测试记录](testing.md) · [源码入口](../firmware/AirPaper/AirPaper.ino)

固件面向 **ESP32-S3-N16R8**，使用 16 MB Flash、8 MB 八线 PSRAM。只保留 SR-EPD37-480X720 的六色照片渲染流程。上电不清屏、不刷测试图，也不等待串口连接。

## 接线前

先看[硬件版本与焊接图](hardware.md)。正式版沿用六色示例 PCB20261113 的信号引脚，启动时先设置空闲电平，GPIO18 保持未配置。所选双 Type-C 开发板的两个接口用途需按实物核对，使用原生 USB 口查看固件日志。先核对转接板的控制器和针序。确认两处 VCC 均为 3.3 V 输入且稳压余量充足后，再从开发板的 3V3 和 GND 取电。核实前断开屏板线束，先做[无屏调试](#无屏调试)。

## 写入现成固件

正式版的 `AirPaper-ESP32S3-N16R8.bin` 是合并镜像，含启动程序、分区表、OTA 选择数据和应用。写入地址为 **0x0**。烧录会覆盖旧程序、分区表和此范围内的配置数据。使用空白开发板，或先备份已有内容。只适用于匹配的、未配置安全启动或 Flash 加密的开发板。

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

脚本使用 [Arduino-ESP32 3.3.8](https://github.com/espressif/arduino-esp32/tree/3.3.8) 和随包固定的 ESP32Drop 源码，按依赖版本准备带流式接收补丁的副本。请勿直接替换成未修改的 ESP32Drop。编译后使用 `build/esp32s3/AirPaper-ESP32S3-N16R8.bin`。如需通过 Arduino CLI 构建并直接上传，可运行 `bash tools/board.sh flash "$PORT"`。此路径按各自偏移写入分段文件。

## 无屏调试

只有开发板时，完成上面的工具链安装后运行 `make firmware-debug`。调试版保留 AirDrop 接收、JPEG 解码、缩放和六色渲染，跳过屏幕 GPIO、SPI 和 DMA 操作。它与正式版分别使用独立的构建目录。

按[烧录说明](#写入现成固件)核对板型、备份和端口后，可在项目根目录写入调试镜像并打开串口。

```bash
python3 -m esptool --chip esp32s3 --port "$PORT" write-flash 0x0 build/esp32s3-debug/AirPaper-ESP32S3-N16R8-debug.bin
python3 -m serial.tools.miniterm "$PORT" 115200
```

启动时串口输出 `mode=NO_PANEL`。投送一张基线 JPEG 后，查看尺寸、方向、日期、接收耗时、缓冲峰值和内存余量。`panel=SKIPPED frame_bytes=172800` 表示已生成整帧并跳过刷屏。`frame_crc32` 是 SPI 重排前整幅 4 位打包画面的 CRC-32，可用于对比相同输入。它不能验证实屏效果或休眠时序。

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
- 归档允许目录和 AppleDouble 附件。文件按字节识别，读取 EXIF 方向、原始拍摄日期和 GPS。只对等比缩放后的照片使用 Natural 六色渲染。白边、日期和地点直接写入最终画面。
- 串口用 `gps=present` 或 `gps=none` 标记是否收到有效坐标，不输出地名或经纬度。屏幕只在[匹配到城市](image-processing.md#底部的日期和地点)时显示图标和中文城市名。需要隐藏地点时，请在分享时移除定位信息。
- 收包、归档、解码任一步失败均不触发刷屏。全刷已开始后若发生断电、驱动异常或 BUSY 超时，软件无法保证恢复原图。

## 串口排查

若出现 `Panel GPIO initialization failed, skipping reception`，固件未能设置屏幕引脚的空闲电平，本次不会启动接收。正常启动后，确认无线和内存均已就绪。出现 `rejected` 时记录格式和上电时间，检查本页的传输限制。刷屏失败的示例如下。

```text
panel=ERROR stage=write_frame cleanup=ERROR elapsed_ms=480
```

`stage` 是最早失败的位置。即使后续清理也出错，仍保留第一次失败。清理返回成功为 `cleanup=OK`，失败为 `ERROR`，未启动总线为 `SKIPPED`。每次取图只刷新一次，排查后需要重新上电。

| stage | 检查方向 |
| --- | --- |
| `invalid_frame` | 检查帧指针及颜色索引。未启动 SPI |
| `start`、`reset` | 检查 DMA 可用量、SPI 初始化、供电和复位信号 |
| `reset_ready`、`frame_ready`、`power_on_ready`、`power_off_ready` | 对应阶段等待就绪超时，核对 BUSY 信号和供电 |
| `prepare`、`write_frame` | 检查控制器命令、SPI 和整帧发送 |
| `power_on`、`refresh`、`power_off`、`sleep` | 检查相应命令的发送结果 |
| `busy_assert` | 全刷后 1 秒内未检测到 BUSY 拉低，核对接线与极性 |
| `refresh_ready` | 全刷后 180 秒内未恢复就绪，记录 BUSY 波形及电压 |
| `cleanup` | 前序命令成功，释放 SPI 设备、总线或恢复 GPIO 空闲电平时出现错误 |

`panel=ASLEEP` 表示已发送控制器关闭驱动电压和深度休眠的命令，已释放 SPI 并恢复引脚空闲电平。请另行确认画面稳定。转接板 VCC 在拔掉 USB 前持续供电。

## 获取构建产物

在 [GitHub Actions](https://github.com/XinShuoWang/AirPaper/actions/workflows/firmware.yml) 选择包含本次更改的成功运行。正式版归档为 `AirPaper-ESP32-S3-N16R8`，调试版单独带 `-debug` 后缀。运行日志另存为 `AirPaper-test-logs`。本地尚未推送的提交不会出现在远端。

每个合并镜像旁的同名 JSON 记录了文件大小、SHA-256、写入地址、构建参数、工具链、源码提交及补丁输入摘要。构建来源没有 Git 记录时，提交号和修改状态为 null。若 dirty 为 true，仅靠提交号无法复原这次构建。把两个版本从同一份源码构建完成后，可运行以下命令核对。

```bash
python3 tests/integration/artifacts_test.py
```
