# AirPaper 测试记录

2026-12-29 · [设计基线 cd6dd42](https://github.com/XinShuoWang/AirPaper/tree/cd6dd4254bb4e3bbb6586c3152effe9f18cc330e) · [接线和使用](firmware.md)

## 目标板编译

Arduino CLI 1.6.1、Arduino-ESP32 3.3.8、Xtensa GCC 14.2、esptool 5.2.0。ESP32-S3、16 MB Flash、OPI PSRAM、原生 USB CDC。交叉编译、链接和合并镜像检查通过。编译器报告程序 1,033,971 字节，静态全局变量 91,804 字节。启动和应用镜像均通过 esptool 校验，分别核对了 0x0、0x8000、0xe000、0x10000 的内容。

随附的 `AirPaper-ESP32S3-N16R8.bin` 为 1,099,648 字节。SHA-256 为 `c5b7ce5cc71ff081d509ec372f6edfe003cc8f5d144bc412ba63397db9f04529`。本地重编译的产物可能随工具、路径和时间戳变化。

## 已完成的测试

| 范围 | 验证结果 |
| --- | --- |
| HTTP 和 DvZip | 48 项检查通过，涵盖逐字节分段、混合压缩和原始记录、gzip、校验错误、超时与拒收。默认用主机 zlib 适配层，另用 miniz 1.15 和对应 ESP-IDF 接口复测 |
| cpio | 通过 odc、newc、crc、各处分段和截断、AppleDouble、重复文件、超限及非法路径测试 |
| JPEG | 8 种 EXIF 方向、大小端日期、闰年、错误日期、4:4:4 / 4:2:2 / 4:2:0、灰度、短读及损坏样本通过。测试含 6048 × 8064 图片和 15,000 次随机变异 |
| 接收至刷屏 | 用 ESP32Drop 的发送端格式封装 11,364,258 字节的真实编码测试 JPEG，双线程传入 64 KiB 环形缓冲区，峰值 65,536 字节，最终模拟发送 172,800 字节 |
| 时限和互斥 | 第 599 秒开始、跨过第 600 秒可完成。恰在第 600 秒拒绝新请求。中断、尾部损坏和两张照片均不刷新。原窗口内可重试，成功后第二张无法覆盖 |
| 六色 | 与 SR Natural 对照一组彩色渐变、一组灰阶和三组伪随机输入。五组各 432 × 576 像素全部一致。验证纯色、居中留白、日期和日期缺失 |
| SPI | 全部 172,800 字节与厂商行列转换结果一致。模拟 74 个 I/O 故障位置、BUSY 卡高和卡低、上电失败、下电失败。无效帧不启动 SPI |
| Arduino 入口 | 使用实际 setup、loop、解码、渲染和 PCB20261113 适配代码，模拟无线启动、堆内存、GPIO、时钟和 SPI。6 个启动场景通过，正常场景只全刷一次 |
| 运行时检查 | Linux x86-64，GCC 14.2。常规测试与 AddressSanitizer、UndefinedBehaviorSanitizer 测试通过。未启用 LeakSanitizer |

JPEG 环形缓冲区、RGB 照片区和打包帧合计 984,832 字节。渲染开始后复用环形缓冲区。这个数字不含解压字典、解码池、EXIF、TLS、无线协议栈及任务开销，不能替代上板后的峰值读数。JPEG 自身没有全文件校验和，部分随机改动仍可形成可解码图像。

## 复现

需要 C11/C++17 编译器、GNU Make、Git、zlib 开发文件、Python 3.9+ 和 Pillow 10.2+。项目已包含运行常规测试所需的 ESP32Drop 源文件。

```bash
python3 -m venv .venv
source .venv/bin/activate
python3 -m pip install 'Pillow>=10.2'
make -j4 test
AIRPAPER_MUTATIONS=5000 make -j4 sanitize
make preview IMAGE=/path/to/photo.jpg
```

预览输出到 `build/host/preview.ppm`，使用与固件相同的 JPEG 解码和六色渲染。预览调色板取自原项目的金毛犬示意图。预览只模拟颜色，不能预测实屏反射率或环境光。

可选的参考比对使用另行检出的 SR 示例，仅在电脑上链接。

```bash
git clone https://github.com/super-rocket/SR-EPD37-480X720.git .work/reference
git -C .work/reference checkout --detach 15f78d486a2fe27e86e53b9d1e333ccc1d521dcf
make reference SR=.work/reference
```

## 还需实机确认

没有连接 iPhone、ESP32-S3 或墨水屏。优先按 [README 的验收清单](../README.md#实机验证) 核验以下三件事。

1. 手机在「自动」和「兼容性最佳」下实际发送的格式、AirDrop 发现、握手及大图持续传输。测试样本使用合成内容，未录制手机流量。
2. 串口中的文件大小、接收耗时、环形缓冲区峰值、RAM 和 PSRAM 最低余量。带附加增益图的 JPEG、渐进式 JPEG、HEIC 和 PNG 应拒绝。
3. 核对引脚后观察屏幕方向和六色。确认 BUSY 拉低再恢复高电平、控制器休眠、电源开关关闭、拔线留图及连续上电稳定性。
