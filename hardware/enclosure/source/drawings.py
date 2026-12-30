"""Generate the R1 drawing set. Dimensions follow Card, sheet layout is sized for R1."""
from html import escape
from model import ROOT, Card, back, cq, envelopes, front, magnets, pads, rib_profiles, stop_profiles

p = Card()
out = ROOT / "drawings"
out.mkdir(exist_ok=True)
ink, grey, thin = "#173c3d", "#527574", "#98b3ae"
teal, amber, sand = "#007769", "#ab5418", "#f0e9d9"
paper, milk, copper = "#fcfbf7", "#ffffff", "#e99b43"
svg = []


def add(s):
    svg.append(s)


def text(x, y, s, size=20, color=ink, weight=500, align="start", attr=""):
    add(f'<text x="{x:g}" y="{y:g}" font-size="{size}" font-weight="{weight}" '
        f'fill="{color}" text-anchor="{align}" {attr}>{escape(str(s))}</text>')


def rect(x, y, w, h, fill="none", line=ink, sw=2, r=0, extra=""):
    add(f'<rect x="{x:g}" y="{y:g}" width="{w:g}" height="{h:g}" rx="{r:g}" '
        f'fill="{fill}" stroke="{line}" stroke-width="{sw:g}" {extra}/>')


def line(x, y, u, v, color=grey, sw=1.5, dash=""):
    extra = f' stroke-dasharray="{dash}"' if dash else ""
    add(f'<path d="M{x:g} {y:g}L{u:g} {v:g}" stroke="{color}" '
        f'stroke-width="{sw:g}" fill="none"{extra}/>')


def circle(x, y, r, fill, stroke=ink, sw=1.5):
    add(f'<circle cx="{x:g}" cy="{y:g}" r="{r:g}" fill="{fill}" '
        f'stroke="{stroke}" stroke-width="{sw:g}"/>')


def dim(x0, x1, y, label, ext, color=teal):
    for x in (x0, x1):
        line(x, ext, x, y+(6 if ext < y else -6), thin, 1.1)
        line(x-4, y+4, x+4, y-4, color, 2)
    line(x0, y, x1, y, color, 1.2)
    text((x1+x0)/2, y-8, label, 19, color, 650, "middle")


def vertical(y0, y1, x, label, ext):
    add('<g transform="rotate(-90)">')
    dim(-y1, -y0, x, label, ext)
    add('</g>')


def header(number, title, sub):
    svg.clear()
    add('<svg xmlns="http://www.w3.org/2000/svg" width="420mm" height="297mm" '
        'viewBox="0 0 1680 1188" font-family="Arial, PingFang SC, Microsoft YaHei, '
        'Noto Sans CJK SC, sans-serif">')
    add(f'<title>AirPaper R1 · {title}</title>')
    rect(0, 0, 1680, 1188, paper, "none")
    text(52, 53, "AirPaper   /   R1", 29, teal, 700)
    text(352, 55, title, 33, ink, 700)
    text(1628, 50, f"ME  {number}   /   04", 19, grey, 600, "end")
    line(52, 82, 1628, 82, ink, 2)
    text(52, 115, sub, 19, grey)
    line(52, 1112, 1628, 1112, grey, 1.5)
    text(52, 1154, "试装版     /     单位 mm     /     以标注和 STEP 为准", 19, ink, 550)
    text(1628, 1154, "装配尺寸待实测      ·      不可直接批量生产", 19, amber, 600, "end")


def save(name):
    (out/f"{name}.svg").write_text("\n".join(svg+["</svg>",""]), encoding="utf-8")


def dimensions():
    header("01", "外形、开窗和内侧定位", "从屏幕正面看向背盖。三视图同高，侧视图左侧为背面，右侧为屏幕。")
    k, y, a, b, c = 8, 214, 112, 770, 995
    w, h = p.width*k, p.height*k
    t = k*p.depth
    mid = a+w/2
    for x in (a, c):
        rect(x, y, w, h, sand, ink, 2.6, p.radius*k)
    aw, ah = (p.active_w+2*p.reveal)*k, (p.active_h+2*p.reveal)*k
    ay = y+h/2-p.active_y*k-ah/2
    rect(mid-aw/2, ay, aw, ah, milk, ink, 2, 0.7*k)
    rect(mid-aw/2+k*p.reveal, ay+k*p.reveal, p.active_w*k, p.active_h*k,
         "#e6efec", teal, 1.25, 0, 'stroke-dasharray="6 3"')
    dim(a, a+w, y-33, f"{p.width:g}", y)
    vertical(y, y+h, a-34, f"{p.height:g}", a)
    dim(mid-aw/2, mid+aw/2, ay+85, f"{aw/k:g}  透孔", ay)
    vertical(ay, ay+ah, mid-aw/2+58, f"{ah/k:g}", mid-aw/2)
    text(mid, y+330, "可视区   AA", 23, teal, 700, "middle")
    text(mid, y+365, f"{p.active_w:.2f} × {p.active_h:.2f}", 23, ink, 600, "middle")
    text(mid, y+410, f"中心  ( 0, +{p.active_y:g} )", 20, grey, 500, "middle")
    text(mid, y+501, f"开窗圆角  R0.7", 19, ink, 550, "middle")
    text(mid, y+535, f"四边各放宽  {p.reveal:.2f}", 19, ink, 550, "middle")
    cut_x = mid+12*k
    line(cut_x, y-9, cut_x, y+h+12, amber, 1.7, "14 6 2 6")
    for yy in (y+28, y+h-12):
        text(cut_x+10, yy, "A", 20, amber, 700)
    text(a+23, y+h-24, f"外角 R{p.radius:g}     正面外缘 R0.45", 18, grey)
    # Side view, projected onto the YZ plane.
    rect(b, y, t, h, sand, ink, 2.5, 3)
    rect(b+p.lid*k, y, p.seam*k, h, teal, teal, 0.5)
    sy = y+(p.height/2-p.mcu_y)*k
    sx = b+p.port_z*k
    rect(sx-p.port_h*k/2, sy-p.port_w*k/2, p.port_h*k, p.port_w*k, milk, ink, 2, p.port_r*k)
    for j in (-p.jack_offset, p.jack_offset):
        rect(sx-1.6*k, sy+j*k-4.6*k, 3.2*k, 9.2*k, "#bdcbc8", grey, 1.4, k*1.5)
        line(sx-26, sy+j*k, sx+26, sy+j*k, grey, 1.1, "5 3")
    dim(b, b+t, y-33, f"{p.depth:g}", y)
    vertical(y, sy, b-27, f"{p.height/2-p.mcu_y:g} 至窗心", b)
    vertical(sy-p.port_w*k/2, sy+p.port_w*k/2, b+t+40, f"{p.port_w:g}", b+t/2)
    dim(sx-p.port_h*k/2, sx+p.port_h*k/2, sy+p.port_w*k/2+74, f"{p.port_h:g}", sy+p.port_w*k/2)
    text(sx, y+515, "USB-C", 20, teal, 700, "middle")
    text(sx, y+547, "R1.6", 18, grey, 550, "middle")
    # Inner face of lid. Show nominal board envelopes with dashed outlines.
    X = lambda x: c+w/2+k*x
    Y = lambda v: y+h/2-k*v
    for px, py, pw, ph, pz in pads(p):
        rect(X(px-pw/2), Y(py+ph/2), pw*k, ph*k, "#b6cfc8", grey, 1.5, 4)
    for _, x, yy in magnets(p):
        circle(X(x), Y(yy), k*(p.disc_d/2+p.mag_slack+p.mag_rim), milk)
        circle(X(x), Y(yy), k*(p.disc_d/2+p.mag_slack), "#dce7e4", teal)
    dim(X(-p.disc_top_x), X(p.disc_top_x), y-33, f"{2*p.disc_top_x:g}  中心距", Y(p.disc_y))
    text(X(0), Y(p.disc_y)+6, f"4 × ⌀{p.disc_d+2*p.mag_slack:g}", 18, teal, 600, "middle")
    dim(X(-p.disc_bottom_x), X(p.disc_bottom_x), Y(-45.95),
        f"{2*p.disc_bottom_x:g}  中心距", Y(-p.disc_y))
    for x, yy, dx, dy, _ in rib_profiles(p):
        rw, rh = (abs(dx) or p.rib_width)*k, (abs(dy) or p.rib_width)*k
        rect(X(x+dx/2)-rw/2, Y(yy+dy/2)-rh/2, rw, rh, copper, amber, 1)
    for points, _ in stop_profiles(p):
        poly = " ".join(f"{X(u):g},{Y(v):g}" for u,v in points)
        add(f'<polygon points="{poly}" fill="{teal}" stroke="{ink}" stroke-width="1"/>')
    for x, yc, width, height in [(p.mcu_left, p.mcu_y, p.mcu_w, p.mcu_h),
            (-p.drv_size/2, p.drv_bottom+p.drv_size/2, p.drv_size, p.drv_size)]:
        rect(X(x), Y(yc+height/2), width*k, height*k, "none", teal, 1.8, 0, 'stroke-dasharray="7 5"')
    text(X(-3), Y(p.mcu_y)+7, "主控板    57.15 × 27.94", 20, teal, 650, "middle")
    text(X(0), Y(-18), "转接板", 21, teal, 650, "middle")
    text(X(0), Y(-18)+32, f"{p.drv_size:g} × {p.drv_size:g}   假设", 19, grey, 600, "middle")
    text(X(25), Y(-17), "加强筋", 17, amber, 650, "middle")
    line(X(24), Y(-14), X(21.5), Y(-5.5), amber)
    text(X(25), Y(-23), "挡角", 18, teal, 650, "middle")
    line(X(24), Y(-24), X(18.45), Y(-32), teal)
    for xx, title in [(mid, "正视   /   前框"), (sx,"左视   /   双口共窗"), (X(0),"背盖内面   /   虚线为板边，浅绿为粘台")]:
        text(xx, 1032, title, 22, ink, 650, "middle")
    text(840, 1084, f"USB 中心距顶 22、34，距背面 {p.port_z:g}   ·   插口间距与高度均为试装假设   ·   开窗标注取最小透孔，正面倒角 0.25", 20, amber, 550, "middle")
    save("dimensions")


def section():
    header("02", "厚度分解和排线回折", "A—A 取 X = +12。左端是卡片顶部。剖面从实体模型截取，磁体和电子件使用占位尺寸。")
    colors = {"front":sand, "back":"#d5cbb3", "glass":"#b3d3dd", "driver":"#79b7a5",
              "FPC_route":copper, "ESP32_S3":"#aad3c7"}
    solids = {"front":front(p), "back":back(p), **dict(envelopes(p))}
    wires = []
    for name, solid in solids.items():
        cut = cq.Workplane("YZ", origin=(12, 0, 0)).newObject([solid.val()]).section()
        for wire in cut.wires().vals():
            points = wire.sample(0.005)[0]
            wires.append((name, points))

    def profile(scale, cx, base):
        for name, points in wires:
            poly = " ".join(f"{cx-v.y*scale:.2f},{base-v.z*scale:.2f}" for v in points)
            fill = "#899aab" if name.startswith("disc_") else colors[name]
            add(f'<polygon points="{poly}" fill="{fill}" stroke="{ink}" stroke-width="1.4"/>')

    profile(15, 840, 444)
    for x, a, label in ((235, 421, "圆磁体"),(535, 355, "主控板"),(1080, 350, "转接板"),(1455, 440, "背盖底板")):
        line(x, a, x, 478, grey)
        text(x, 503, label, 20, ink, 600, "middle")
    for x, y, label in ((194, 274, "前框"), (662, 291, "玻璃"), (1168, 307, "净空"),(1490, 293, "排线")):
        text(x, 193, label, 20, ink, 650, "middle")
        line(x, 205, x, y, grey)
    vertical(444-15*p.depth, 444, 86, f"{p.depth:g}", 120)
    line(52, 550, 1628, 550, thin)
    text(60, 606, "01     屏幕与控制板", 24, teal, 700)
    text(793, 606, "02     排线局部放大", 24, teal, 700)
    rows = [
        ("前框  +  窗口胶", f"{p.lip:.2f} + {p.display_tape:.2f}"),
        ("玻璃  /  不含 PF", f"{p.glass_t:.2f}"),
        ("玻璃背面到转接板", f"{p.aa_z-p.glass_t-p.drv_base-p.drv_pcb-p.drv_component:.2f}"),
        ("转接板 PCB  +  元件", f"{p.drv_pcb:.2f} + {p.drv_component:.2f}"),
        ("元件底到背盖内面", f"{p.drv_base-p.lid:.2f}"),
        ("背盖底板", f"{p.lid:.2f}"),
        ("从背面到前框顶面", f"{p.depth:.2f}"),
    ]
    for i, (key, value) in enumerate(rows):
        yy = 670+i*50
        line(60, yy+15, 704, yy+15, thin, 1)
        text(63, yy, key, 21, ink if i<6 else teal, 550)
        text(701, yy, value, 22, ink if i<6 else teal, 650, "end")
    text(60, 1046, "主控上方 1.20，转接板上方 1.00。", 19, grey)
    text(60, 1081, "合壳胶缝 0.15 已包含在总厚内。", 19, grey)
    add('<clipPath id="detail"><rect x="797" y="655" width="810" height="350"/></clipPath>')
    add('<g clip-path="url(#detail)">')
    profile(34, 1596-48*34, 1050)
    add('</g>')
    text(821, 713, "裸屏", 18, ink, 600)
    text(927, 791, "PCB", 19, ink, 600)
    text(1290, 770, f"R {p.bend:.2f}", 20, amber, 650)
    line(1360, 766, 1501, 760, amber)
    pos = lambda y: 1596-(48+y)*34
    dim(pos(p.fpc_tip), pos(p.drv_bottom), 930, f"搭接 {p.fpc_tip-p.drv_bottom:.2f}", 816, amber)
    text(800, 1046, "回折半径为几何假设。装配前确认允许弯曲区域和最小半径。", 19, amber, 600)
    text(800, 1081, "FPC 全程按端子宽 26 预留。禁折焊区，禁止强压合盖。", 19, grey)
    save("section")


def assembly():
    header("03", "分层装配与定位", "沿 Z 轴拉开示意。前框在上，平背盖在下。图中转接板元件面朝背盖，玻璃直接粘在前框内侧。")
    # Parallel oblique projection. Separation is illustrative, footprints to scale.
    def layer(x, y, width, height, z, fill, r=0.5, sw=1.8, pen=ink):
        add(f'<g transform="matrix(6.6 1.9 3.8 -2.1 558 {z:g})">')
        rect(x-width/2, y-height/2, width, height, fill, pen, sw/5, r)
        add('</g>')

    def sides(x, y, w, h, z, base, col):
        # Front- and right-facing walls connect the two projected surfaces.
        a, b = x+w/2, y-h/2
        pts = [(a-w,b), (a,b), (a,b+h)]
        path = " ".join(f"{558+6.6*u+3.8*v:g},{level+1.9*u-2.1*v:g}"
                        for level, polygon in ((z, pts), (base, pts[::-1])) for u,v in polygon)
        add(f'<polygon points="{path}" fill="{col}" stroke="{ink}" stroke-width="1.5"/>')
        line(558+6.6*a+3.8*b, z+1.9*a-2.1*b, 558+6.6*a+3.8*b, base+1.9*a-2.1*b, ink)

    for x, y in ((-32, 45), (32,45),(-32,-45),(32,-45)):
        xx = 558+6.6*x+3.8*y
        line(xx, 310+1.9*x-2.1*y, xx, 910+1.9*x-2.1*y, thin, 1.2, "7 8")
    for z in (925, 918):
        layer(0, 0, p.width, p.height, z, sand, p.radius)
    for x, y, w, h, z in pads(p):
        sides(x, y, w, h, 916-(z-p.lid)*4, 916, "#c5b995")
        layer(x, y, w, h, 916-(z-p.lid)*4, milk)
    rim = p.disc_d+2*(p.mag_slack+p.mag_rim)
    for _, x, y in magnets(p):
        layer(x, y, rim, rim, 912, milk, rim/2)
        layer(x, y, p.disc_d, p.disc_d, 907, "#8195a5", p.disc_d/2)

    def feature(points, fill):
        path = " ".join(f"{558+6.6*x+3.8*y:g},{916+1.9*x-2.1*y-4*(z-p.lid):g}"
                        for x,y,z in points)
        add(f'<polygon points="{path}" fill="{fill}" stroke="{ink}" stroke-width="1.1"/>')

    for vertices, z in stop_profiles(p):
        for (x, y), (u, v) in zip(vertices, vertices[1:]+vertices[:1]):
            feature([(x,y,p.lid), (u,v,p.lid), (u,v,z), (x,y,z)], "#72aa98")
        feature([(x,y,z) for x,y in vertices], teal)
    for x, y, dx, dy, z in rib_profiles(p):
        feature([(x,y,z), (x+dx,y+dy,p.lid), (x,y,p.lid)], copper)
    for z, fill in ((752, "#629c91"), (729,"#abdbcc")):
        if z==729:
            sides(p.mcu_left+p.mcu_w/2, p.mcu_y, p.mcu_w, p.mcu_h, 729, 752, "#629c91")
            sides(0,p.drv_bottom+p.drv_size/2,p.drv_size,p.drv_size,729,752,"#629c91")
        layer(p.mcu_left+p.mcu_w/2, p.mcu_y, p.mcu_w, p.mcu_h, z, fill)
        layer(0, p.drv_bottom+p.drv_size/2, p.drv_size, p.drv_size, z, fill)
    layer(p.mcu_left+p.mcu_w+p.antenna/2, p.mcu_y, p.antenna,18,740, "#375c57")
    for y in (p.mcu_y-p.jack_offset, p.mcu_y+p.jack_offset):
        layer(p.mcu_left+1, y, 6, 9.2, 726, "#c4d0d3", 1)
    layer(0, p.glass_top-p.glass_h/2, p.glass_w, p.glass_h, 534, "#9bbec8")
    layer(0, p.glass_top-p.glass_h/2, p.glass_w, p.glass_h, 528, "#c2dce1")
    layer(0, p.active_y, p.active_w, p.active_h, 526, "#f3f7f5")
    layer(0, p.glass_bottom-10, p.fpc_width, 20, 529, copper)
    for z, col in ((346, "#cbbfa5"), (311, sand)):
        if z == 311:
            sides(0, 0, p.width-1.6, p.height-1.6, 311, 346, "#d8cfbb")
        add(f'<g transform="matrix(6.6 1.9 3.8 -2.1 558 {z})">')
        x0,y0 = p.width/2,p.height/2
        a,b = p.active_w/2+p.reveal,p.active_h/2+p.reveal
        r = p.radius
        add(f'<path fill="{col}" stroke="{ink}" stroke-width=".4" fill-rule="evenodd" '
            f'd="M{-x0+r} {-y0}H{x0-r}q{r} 0 {r} {r}V{y0-r}q0 {r} {-r} {r}H{-x0+r}'
            f'q{-r} 0 {-r} {-r}V{-y0+r}q0 {-r} {r} {-r}Z M{-a} {p.active_y-b}'
            f'h{2*a}v{2*b}h{-2*a}Z"/></g>')
    notes = [
        ("01", "前框", "先核对开窗与屏幕方向，再贴边胶。", 313, 902),
        ("02", "屏幕和排线", "排线向底边引出，试折后再定位板件。", 520, 881),
        ("03", "主控和屏幕转接板", "双 USB 朝左，U1 朝上，焊线避开天线。", 708, 855),
        ("04", "背盖、挡角和加强筋", "四枚圆磁铁先试吸。胶片仅贴在粘台上。", 925, 890)
    ]
    for index, title, note, yy, start in notes:
        circle(start, yy, 5, teal, teal)
        line(start, yy, 1050, yy, teal, 1.5)
        text(1084, yy+6, index, 23, teal, 700)
        text(1144, yy+6, title, 25, ink, 650)
        text(1084, yy+49, note, 20, grey)
    text(1084, 1069, "图示拉开距离不作尺寸依据。", 18, amber, 600)
    save("assembly")


def stops():
    header("04", "板边限位与三角加强筋",
           "沿 X 方向局部剖视，背盖外面朝下。两图同一比例，橙色标出与挡角和背盖一体成型的加强筋。")
    lid = back(p)
    boards = dict(envelopes(p))
    k, base = 46, 680
    for index, (name, label, left, edge, cut) in enumerate([
        ("ESP32_S3", "主控右下角", 76, p.mcu_left+p.mcu_w, p.mcu_y-p.mcu_h/2+2),
        ("driver", "转接板右下角", 882, p.drv_size/2, p.drv_bottom+5)
    ]):
        text(left, 182, label, 26, teal, 700)
        text(left+702, 182, f"Y = {cut:.2f}", 20, grey, 600, "end")
        X = lambda x: left+(x-edge+7.5)*k
        Z = lambda z: base-k*z
        add(f'<clipPath id="cut{index}"><rect x="{left}" y="258" width="702" height="425"/></clipPath>')
        add(f'<g clip-path="url(#cut{index})">')
        for body, fill in ((lid, sand), (boards[name], "#aad3c7")):
            section = cq.Workplane("XZ", origin=(0, cut, 0)).newObject([body.val()]).section()
            for wire in section.wires().vals():
                path = " ".join(f"{X(v.x):g},{Z(v.z):g}" for v in wire.sample(0.005)[0])
                add(f'<polygon points="{path}" fill="{fill}" stroke="{ink}" stroke-width="1.8"/>')
        rx, _, run, _, height = next(r for r in rib_profiles(p) if r[2]>0 and r[1]==cut)
        add(f'<path d="M{X(rx):g} {Z(height):g}L{X(rx+run):g} {Z(p.lid):g}H{X(rx):g}Z" '
            f'fill="{copper}" stroke="{amber}" stroke-width="1.5"/>')
        add('</g>')
        text(left+138, 338, "主控占位" if not index else "转接板 PCB", 21, ink, 650, "middle")
        if index:
            plane = p.drv_base+p.drv_component
            rect(X(edge-3.3), Z(plane), k*2.6, k*p.pcb_tape, teal, "none")
            text(left+76, 444, f"胶厚 {p.pcb_tape:.2f}", 19, teal, 600, "middle")
            line(left+128, 438, X(edge-2), Z(plane-p.pcb_tape/2), teal)
        # Enlarge the gap callout, keeping extension lines at true scale.
        gap = X(edge+p.stop_play/2)
        text(gap, 233, f"板边单侧 {p.stop_play:.2f}", 19, teal, 650, "middle")
        for pos in (X(edge), X(edge+p.stop_play)):
            line(pos, 245, pos, Z(height+0.2), teal, 1.3, "5 4")
        line(gap-22, 251, gap+22, 251, teal)
        text(left+586, 380 if index else 476, "三角加强筋", 20, amber, 650, "middle")
        line(left+586, 392 if index else 488, X(rx+run*0.32), Z((height+p.lid)/2), amber)
        dim(X(rx), X(rx+run), 730, f"{run:.2f}", Z(p.lid))
        line(left, 774, left+702, 774, thin)
    for i, (title, lines) in enumerate([
        ("主控  /  四个挡角，六根筋", (
            "USB 侧挡边厚 0.80，距前框内壁 0.30。两角从上、下侧加筋。",
            "天线侧两角各有两根筋，给板端留出插拔受力面。",
            "四个粘台顶面 Z = 2.20，板底 Z = 2.40，挡角顶 Z = 3.40。")),
        ("转接板  /  四个挡角，八根筋", (
            "两侧加强筋向外伸 4.20，上下两边伸 3.80。筋宽均为 1.40。",
            "下方两挡角之间留 28.00，居中走 26.00 宽的排线。",
            "四个粘台顶面 Z = 6.80，板底 Z = 7.00，挡角顶 Z = 8.00。"))
    ]):
        x = 76+i*806
        text(x, 832, title, 24, ink, 650)
        for j, note in enumerate(lines):
            text(x, 892+j*51, note, 20, grey)
    text(76, 1070, "挡角只限制平面滑移。板件必须能自然落座，禁止压入、掰开挡角或让屏幕承担夹紧力。", 21, amber, 600)
    save("stops")


if __name__ == "__main__":
    dimensions()
    section()
    assembly()
    stops()
