# 组件来源

- [ESP32Drop](https://github.com/s-iwaki-d/ESP32Drop/tree/92bdc1221924ca522f3ccbebbd9353612ce5b2d7) 由 MIRO 发布。保留 [原许可](ESP32Drop/LICENSE)、库清单与源文件。构建时在临时目录应用 [AirPaper 流式接收补丁](../patches/esp32drop-stream.patch)。随库的自签名证书和示例密钥公开可见，不能用于验证收发双方身份。
- [TJpgDec R0.03](../firmware/AirPaper/src/tjpgd/README.md) 由 ChaN 发布。来源、配置及修改说明随解码器保存。
- [SR-EPD37 示例及来源记录](https://github.com/super-rocket/SR-EPD37-480X720/blob/15f78d486a2fe27e86e53b9d1e333ccc1d521dcf/software/examples/epd37-jd7601/ATTRIBUTION.md) 提供 JD7601 时序、PCB20261113 接线和像素顺序。参考驱动 Copyright (c) 2026 OSPTEK，采用 [CC BY 4.0](https://creativecommons.org/licenses/by/4.0/)。AirPaper 使用独立的 C++ 总线接口、8 列分块转置和 BUSY 状态检查。照片区使用独立实现的 Natural 六色转换，支持奇数宽度和局部留白。未打包 SR 的图像风格源码，参考比对仅在用户提供该仓库时编译。

## 离线地名和字形

[城市表与点阵](../firmware/AirPaper/src/image/places_data.h)已随源码提供。正常构建无需下载数据、安装字体或运行生成器。

- 城市和坐标取自 [Natural Earth 1:10m Populated Places v5.1.2](https://raw.githubusercontent.com/nvkelso/natural-earth-vector/v5.1.2/geojson/ne_10m_populated_places.geojson)，数据属于[公有领域](https://www.naturalearthdata.com/about/terms-of-use/)。生成器按行政中心、人口和地图层级筛选，过滤区县、街道等名称，使用 [OpenCC](https://pypi.org/project/opencc-python-reimplemented/) 将中文名转成简体。表中有 4,535 个点位，坐标取自几何点，四舍五入至 0.01°，按纬度排序。城市名可能有异译，点位不代表行政边界。
- 973 个日期和地名字形来自[霞鹜文楷 Medium 1.530](https://github.com/lxgw/LxgwWenKai/releases/download/v1.530/LXGWWenKai-Medium.ttf)。生成器将字形转成 28 × 28 的单色点阵。字形子集沿用 [SIL Open Font License 1.1](locations/LICENSE)，构建脚本和 CI 会在固件旁附上 `locations-LICENSE.txt`。

重建时将上面两个数据文件分别保存为 `ne_10m_populated_places.geojson` 和 `LXGWWenKai-Medium.ttf`。在项目根目录使用[生成脚本](../tools/places.py)。仓库版本使用 Pillow 11.3.0 和 FreeType 2.13.3，不同栅格化版本可能产生像素差异。

```bash
python3 -m pip install Pillow==11.3.0 opencc-python-reimplemented==0.1.7
python3 tools/places.py ne_10m_populated_places.geojson LXGWWenKai-Medium.ttf
```
