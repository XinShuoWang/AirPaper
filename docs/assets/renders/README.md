# 产品概念图

三张生活场景由内置 ImageGen 生成，参考图为项目内的[六色画面](../examples/golden-retriever.png)。用于展示外观和使用设想。外廓、开孔和厚度以 [R1 工程模型](../../../hardware/enclosure/step/assembly.step)为准。冰箱吸附需要实测，画面无法验证磁力。

## 共用提示词

Use case: product-mockup. Create a beautiful, photorealistic editorial product photograph of AirPaper, a small handheld matte warm-white 3D-printed external shell like a miniature paper postcard, not a standing picture frame. A portrait 68.4 mm x 96 mm card, 11.8 mm thick with softly rounded small corners. The front has a physical warm-white 8.4 mm border left and right, about 6.5 mm at top, 12 mm at bottom. The ENTIRE image supplied as reference is the printed e-ink display bitmap, mount it unchanged in the recessed portrait opening. Keep this dithered golden retriever with red scarf on the coast, all its internal white margins and a single centered small date "2026.08.16" under the photo on the display. No gloss. The case has a single elongated rounded slot on its LEFT edge near the top with TWO adjacent USB-C plugs inside. The RIGHT edge is completely blank. Both ports are internal and do not protrude. Absolutely NO stand, no protrusions, no supports, no feet, no lettering outside that date, no logos, no buttons or LEDs, no attached wires. Natural soft light, restrained sophisticated minimal industrial design, realistic soft highlights and contact shadows.

## [hero.png](hero.png)

A relaxed overhead product portrait. Landscape 3:2 image. Just ONE complete card lying fully FLAT face up on a softly lit, pale oatmeal textured desk, in a slight diagonal with its top toward upper left, immaculate right edge in view. Shoot from the right hiding the left edge completely, so no USB ports should be visible. Fill about 80 percent of the height with the card. A broad low-contrast diagonal stripe of window light, muted olive soft botanical shadows near far corners. Exquisite light, tactile off-white ceramic-like finish. No props. Camera nearly overhead, showing enough edge thickness for realism.

## [hand.png](hand.png)

A close editorial photograph of a single adult's hand holding this one palm-sized device by its two edges like a compact instant photo, upright against a softly blurred warm grey sunlit room, no face. Realistic scale, 68.4 mm width is less than adult palm width. Perfectly head-on view of the front face. No ports or side walls visible. Thumb just touches lower left edge without obscuring the display. Clear foreground product, short clean nails. Landscape 3:2 image.

## [fridge.png](fridge.png)

A sunlit architectural lifestyle photograph of this one small card held directly against the vertical brushed stainless steel fridge door by invisible built-in magnets, completely flush. Show front and slight right edge in view, left edge is hidden so no USB port is visible. Off to the right at the edge of the picture, the refrigerator handle and second door, beyond a very soft blurred kitchen with muted greenery. Tight landscape 3:2 composition, device fills about 60 percent of image height. No other magnets, props or pictures. No visible magnetic hardware.

## 从 CAD 重现工程视图

[正面](front.png) · [背面](back.png) · [双口侧面](side.png) · [背盖内侧](inside.png) · [爆炸图](exploded.png) · [厚度对比](../diagrams/thickness.svg)

工程视图直接加载前框和背盖 STL，屏幕使用项目的金毛图片作纹理。背盖内侧图只显示打印件，便于区分板边挡角、三角加强筋、贴胶台面和四个圆形磁槽。爆炸图中的两个绿色块分别表示 ESP32 主控板和屏幕转接板的预留体积。四枚小圆磁铁分两排展开，下排间距较大，给排线留出空间。端口内部仅为示意。爆炸间距用于观察分层，不能当作装配间距。

在仓库根目录使用[外壳模型](../../../hardware/enclosure/source/model.py)的 CadQuery 环境运行第一行。在独立的 Python 3.11 环境中安装 `bpy==4.3.0` 和 `numpy==1.26.4` 后运行第二行。用 `draft` 替换 `render` 可将草稿输出至 `build/cad-preview/`。

```bash
python tools/render_cad.py extract
python tools/render_cad.py render
```

只更新背盖内侧和爆炸图时，第二行用 `python tools/render_cad.py render --views inside exploded`。
