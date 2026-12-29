# 组件来源

- [ESP32Drop](https://github.com/s-iwaki-d/ESP32Drop/tree/92bdc1221924ca522f3ccbebbd9353612ce5b2d7) 由 MIRO 发布。保留 [原许可](ESP32Drop/LICENSE)、库清单与源文件。构建时在临时目录应用 [AirPaper 流式接收补丁](../patches/esp32drop-stream.patch)。随库的自签名证书和示例密钥公开可见，不能用于验证收发双方身份。
- [TJpgDec R0.03](../firmware/AirPaper/src/tjpgd/README.md) 由 ChaN 发布。来源、配置及修改说明随解码器保存。
- [SR-EPD37 示例及来源记录](https://github.com/super-rocket/SR-EPD37-480X720/blob/15f78d486a2fe27e86e53b9d1e333ccc1d521dcf/software/examples/epd37-jd7601/ATTRIBUTION.md) 提供 JD7601 时序、PCB20261113 接线和像素顺序。参考驱动 Copyright (c) 2026 OSPTEK，采用 [CC BY 4.0](https://creativecommons.org/licenses/by/4.0/)。AirPaper 使用独立的 C++ 总线接口、8 列分块转置和 BUSY 状态检查。照片区使用独立实现的 Natural 六色转换，支持奇数宽度和局部留白。未打包 SR 的图像风格源码，参考比对仅在用户提供该仓库时编译。
