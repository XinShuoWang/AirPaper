"""Candidate dimensions only. Never overwrite R1 or produce a print pack."""
from dataclasses import replace
from math import pi
from pathlib import Path
import sys
from tempfile import TemporaryDirectory

here = Path(__file__).resolve().parent
project = here.parents[3]
sys.path.insert(0, str(here.parents[1] / 'source'))
import model as m
import check_adapter as adapter


base = m.Card()
# Keep the physical tip fixed relative to the adapter in every comparison.
# The R1 value is inferred. Obtain actual values from a soldered assembly.
overlap = base.fpc_tip - base.drv_bottom
case = replace(base, width=70.4, height=100, depth=13.8,
               mcu_w=58.15, mcu_h=28.94, mcu_left=-32.2, mcu_base=3.0,
               port_w=28, port_h=7.2, stop_play=.30,
               drv_bottom=-42.25, disc_y=42.5, disc_bottom_x=26.9,
               fpc_overlap=overlap)


def gap(q):
    return q.glass_bottom-q.fpc_lead-q.bend-q.fpc_t/2+q.height/2-q.wall


def dimensions(p):
    print('Comparing the same assumed solder joint. Units mm.')
    for desc, q in [('R1', base), ('depth only', replace(base, depth=p.depth, fpc_overlap=overlap)),
                    ('study', p), ('short', replace(p, fpc_length=19.7)),
                    ('long', replace(p, fpc_length=20.3))]:
        print(f'{desc}: C {q.fpc_tip-q.drv_bottom:.4f}, S {q.fpc_lead:.4f}, '
              f'inner R {q.bend-q.fpc_t/2:.4f}, wall {gap(q):.4f}, '
              f'return to PCB edge {q.fpc_lead+q.drv_bottom-q.glass_bottom:.4f}')
    max_lead = p.height/2-p.wall+p.glass_bottom-p.bend-p.fpc_t/2-.30
    offset = pi*p.bend + p.drv_bottom - p.glass_bottom
    print(f'C limits for 19.7..20.3 at fixed stack: {20.3-offset-2*max_lead:.5f}, '
          f'{min(p.drv_landing, 19.7-offset-2*p.fpc_min_lead):.5f}')
    print(f'USB bridge {p.port_z-p.port_h/2-p.lid-p.seam:.3f}')
    print(f'PCB vs glass: {p.aa_z-p.glass_t-p.mcu_base-p.mcu_t:.3f} MCU, '
          f'{p.aa_z-p.glass_t-p.drv_base-p.drv_component-p.drv_pcb:.3f} adapter')


def additional_checks(p):
    front, back = m.front(p), m.back(p)
    refs = dict(m.envelopes(p))
    shapes = {'front': front, 'back': back, **{'REF_'+k:v for k,v in refs.items()}}
    display = m.cq.Compound.makeCompound([refs[k].val() for k in ('glass','FPC_route','driver')])
    for dz in range(48, 40, -1):
        hit = display.translate((0, 0, -dz/4)).intersect(front.val())
        m.require(hit.Volume()<1e-5, 'display approach')
    print('8 extra approach poses from Z offset -12 to -10.25 clear')
    for length in (19.7, 20.3):
        q = replace(p, fpc_length=length)
        m.require(q.fpc_lead+q.drv_bottom-q.glass_bottom>0, 'tangent on board')
        print('FPC length', length)
        m.check_clearance(q, {**shapes, 'REF_FPC_route':m.ribbon(q)})

    def gauge(q, sign, dy, dz):
        face = q.mcu_left-q.jack_overhang
        return (m.cq.Workplane('YZ', origin=(face-10, q.mcu_y+sign*q.jack_offset+dy, q.port_z+dz))
                .rect(13,5.4).extrude(10).edges('|X').fillet(1.3))

    # Negative control. The smaller board sitting at the centre allows the
    # cable to enter too far. Record exactly which offsets hit the rear stops.
    small = replace(p, mcu_w=base.mcu_w-1, mcu_h=base.mcu_h-1,
                    mcu_left=p.mcu_left+(p.mcu_w-base.mcu_w+1)/2)
    probes = [(sign,dy,dz) for sign in (-1,1) for dy in (-.5,0,.5) for dz in (-.4,0,.4)]
    hits = []
    for sign,dy,dz in probes:
        volume = gauge(small, sign, dy, dz).val().intersect(back.val()).Volume()
        if volume >= 1e-5:
            hits.append((small.mcu_y+sign*small.jack_offset,dy,dz,round(volume,6)))
    centre_hits = [hit for hit in hits if hit[1:3] == (0, 0)]
    m.require(len(centre_hits) == 2, 'Recheck the centred USB clearance example')
    print(f'Centred small board: {len(hits)}/{len(probes)} rear clashes, '
          f'including both ports at zero offset: {centre_hits}')

    for delta in (-1,0,1):
        # Keep the PCB USB edge on one X datum. Centre only along Y.
        # Use the very same enclosure for all boards.
        q = replace(p, mcu_w=base.mcu_w+delta, mcu_h=base.mcu_h+delta)
        board = dict(m.envelopes(q))['ESP32_S3']
        items = {**shapes, 'REF_ESP32_S3':board}
        print(f'MCU {q.mcu_w:.2f} x {q.mcu_h:.2f}, socket inset '
              f'{q.width/2+q.mcu_left-q.jack_overhang:.2f}, '
              f'edge gaps left {p.stop_play:.2f}, right {p.stop_play+p.mcu_w-q.mcu_w:.2f}, '
              f'top/bottom {p.stop_play+(p.mcu_h-q.mcu_h)/2:.2f} each')
        m.check_clearance(q, items)
        for sign,dy,dz in probes:
            plug = gauge(q, sign, dy, dz)
            for name, item in items.items():
                m.require(plug.val().intersect(item.val()).Volume()<1e-5, 'plug / '+name)
    print('54 straight overmould sweeps clear. No electrical mating or retention test.')
    # The oversize envelope is useful to choose a frame. To avoid board travel,
    # adapt the back to measured board dimensions before printing.
    for delta in (-1,0):
        q = replace(p, mcu_w=base.mcu_w+delta, mcu_h=base.mcu_h+delta)
        items = {**shapes, 'back': m.back(q), 'REF_ESP32_S3':dict(m.envelopes(q))['ESP32_S3']}
        print(f'Matched back for {q.mcu_w:.2f} x {q.mcu_h:.2f}, same front and USB datum')
        m.check_clearance(q, items)
        m.check_fit(q, items)
        for sign,dy,dz in probes:
            plug = gauge(q, sign, dy, dz)
            m.require(plug.val().intersect(items['back'].val()).Volume()<1e-5, 'plug / matched back')
    print('Both adjusted backs clear, 0.30 mm single-axis play.')


def study(p):
    dimensions(p)
    with TemporaryDirectory() as work:
        m.export(p, root=work, assembly_name='FIT_STUDY_ONLY')
        additional_checks(p)
        if len(sys.argv) > 1:
            adapter.check(Path(sys.argv[1]), p)
        # Keep the tracked review snapshot unchanged on a verification run.
        path = project / 'build/AirPaper-fit-study/STUDY-ONLY.step'
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_bytes((Path(work) / 'step/assembly.step').read_bytes())
        print(path.relative_to(project), 'exported. For review only.')


if __name__ == '__main__':
    study(case)
