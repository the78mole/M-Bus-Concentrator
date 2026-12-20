#!/usr/bin/env python3
"""Draw the simplified schematics of the simulation models (IEC symbols) for docs/simulation.md.

Usage: python3 schematics.py      (needs schemdraw >= 0.19, matplotlib)
Writes ../docs/img/sch-*.svg. Reference designators are the ones of the KiCad schematic.
"""
import pathlib
import schemdraw
import schemdraw.elements as elm

schemdraw.use('matplotlib')
IMG = pathlib.Path(__file__).resolve().parent.parent / 'docs' / 'img'
R = elm.ResistorIEC          # IEC: rectangular resistors; elm.Inductor draws the semicircle coil
TOP, GND = 9, 0              # supply rail and ground level of the master drawings


def drawing():
    d = schemdraw.Drawing(show=False, fontsize=10)
    d.config(unit=2)
    return d


def wire(d, *pts):
    for a, b in zip(pts, pts[1:]):
        d.add(elm.Line().at(a).to(b))


def gnd(d, pt):
    d.add(elm.Ground().at(pt))


def tvs(d, x, y, y2, name):
    d.add(elm.Dot().at((x, y)))
    d.add(elm.DiodeTVS().at((x, y)).down().to((x, y2)).label(f'{name}\n36 V', loc='bot'))
    gnd(d, (x, y2))


def boost_and_driver(d, orig):
    """34 V source with the output capacitors, TX input, BC817 level shifter; returns the driver node."""
    d.add(elm.SourceV().at((0, GND)).up().to((0, TOP)).label('34 V\nboost', loc='bot'))
    gnd(d, (0, GND))
    d.add(elm.Label().at((1, TOP + .4)).label('V_MBUS'))
    d.add(elm.Dot().at((2, TOP)))
    d.add(elm.Capacitor().at((2, TOP)).down().to((2, GND)).label('C12-C14\n56 µF', loc='bot'))
    gnd(d, (2, GND))
    d.add(elm.Dot(open=True).at((3.5, 3)).label('IO21 (TX)', loc='top'))
    d.add(R().at((3.5, 3)).right().to((6, 3)).label('R26 1k'))
    d.add(elm.Dot().at((6, 3)))
    wire(d, (6, 3), (7, 3))
    d.add(R().at((6, 3)).down().to((6, GND)).label('R27\n10k', loc='bot'))
    gnd(d, (6, GND))
    q2 = d.add(elm.BjtNpn(circle=True).theta(0).at((7, 3)).anchor('base').label('Q2\nBC817', loc='right'))
    wire(d, q2.emitter, (q2.emitter[0], GND)); gnd(d, (q2.emitter[0], GND))
    nb = (q2.collector[0], 6)
    wire(d, q2.collector, nb)
    d.add(elm.Dot().at(nb))
    d.add(R().at(nb).up().to((nb[0], TOP)).label('R28\n39k', loc='bot'))
    d.add(elm.Dot().at((nb[0], TOP)))
    wire(d, nb, (11, 6))
    d.add(elm.Dot().at((11, 6)))
    if orig:
        d.add(R().at((11, 6)).down().to((11, GND)).label('22k', loc='bot'))
    else:
        d.add(elm.Zener().at((11, 6)).down().to((11, GND)).reverse().label('D3\nBZX84C13', loc='bot'))
    gnd(d, (11, GND))
    return (11, 6)


def master(orig=False):
    d = drawing()
    nb = boost_and_driver(d, orig)
    wire(d, (0, TOP), (19, TOP))
    if orig:
        wire(d, nb, (13, 6), (13, 5), (14, 5))
        q3 = d.add(elm.BjtPnp(circle=True).theta(0).at((14, 5)).anchor('base').label('BCP53', loc='right'))
        mb = q3.emitter
        wire(d, q3.collector, (q3.collector[0], GND)); gnd(d, (q3.collector[0], GND))
    else:
        wire(d, nb, (14, 6))
        wire(d, (14, 4), (14, 7.5))
        d.add(elm.Dot().at((14, 6)))
        q4 = d.add(elm.BjtNpn(circle=True).theta(0).at((14, 7.5)).anchor('base').label('Q4 BCX56', loc='right'))
        q3 = d.add(elm.BjtPnp(circle=True).theta(0).at((14, 4)).anchor('base').label('Q3 MJD45H11', loc='right'))
        wire(d, q4.collector, (q4.collector[0], TOP)); d.add(elm.Dot().at((q4.collector[0], TOP)))
        wire(d, q4.emitter, q3.emitter)
        mb = (q4.emitter[0], (q4.emitter[1] + q3.emitter[1]) / 2)
        wire(d, q3.collector, (q3.collector[0], GND)); gnd(d, (q3.collector[0], GND))
    d.add(elm.Dot().at(mb))
    wire(d, mb, (33, mb[1]))
    d.add(elm.Dot().at((18, mb[1])))
    d.add(R().at((18, TOP)).down().to((18, mb[1])).label('R29\n220k', loc='bot'))
    d.add(elm.Dot().at((18, TOP)))
    if orig:
        d.add(R().at((19, TOP)).right().label('10 Ω\nshunt', loc='bot'))
        d.add(elm.Fuse().right().label('PTC\n50 mA', loc='bot'))
    else:
        d.add(R().at((19, TOP)).right().label('R30 0.5 Ω\nshunt', loc='bot'))
        d.add(R().right().label('R38 1 Ω\npulse-proof', loc='bot'))
        d.add(elm.Fuse().right().label('F1\nPTC 1.5 A', loc='bot'))
    d.add(elm.Line().right().to((33, TOP)))
    d.add(elm.Dot(open=True).at((33, TOP)).label('MBus+ (J2.1)', loc='right'))
    d.add(elm.Dot(open=True).at((33, mb[1])).label('MBus− (J2.2)', loc='right'))
    tvs(d, 29, TOP, TOP - 2, 'D5')
    tvs(d, 31, mb[1], GND, 'D4')
    return d


def receiver():
    d = drawing()
    d.add(elm.Vdd().at((2, 9)).label('V_MBUS'))
    wire(d, (2, 9), (2, 8))
    d.add(elm.Dot().at((2, 8)))
    d.add(R().at((2, 8)).down().to((2, 5)).label('R30\n0.5 Ω', loc='bot'))
    d.add(elm.Dot().at((2, 5)))
    d.add(R().at((2, 5)).down().to((2, 2.5)).label('R38\n1 Ω', loc='bot'))
    d.add(elm.Fuse().at((2, 2.5)).down().to((2, 0)).label('F1\nPTC', loc='bot'))
    d.add(elm.Dot(open=True).at((2, 0)).label('MBus+ (J2.1)', loc='bot'))
    ina = d.add(elm.Opamp(leads=True).flip().at((10.5, 6.6)).anchor('in2').right()
                .label('U7\nINA169', loc='center', ofst=(-.4, 0)))
    p, n, o = ina.in2, ina.in1, ina.out
    wire(d, (2, 8), (9.5, 8), (9.5, p[1]), p)
    d.add(R().at((2, 5)).right().to((5.5, 5)).label('R37 1k'))
    wire(d, (5.5, 5), (10, 5), (10, n[1]), n)
    for x, flip, name in ((6.5, False, 'D9'), (8.5, True, 'D10')):
        d.add(elm.Dot().at((x, 8))); d.add(elm.Dot().at((x, 5)))
        e = elm.Diode().at((x, 8)).down().to((x, 5)).label(name, loc='bot')
        d.add(e.reverse() if flip else e)
    d.add(elm.Label().at((7.5, 8.5)).label('2× 1N4148WS'))
    q = (o[0] + 1.5, o[1])
    wire(d, o, q, (q[0] + 1, q[1]))
    d.add(elm.Dot().at(q))
    d.add(R().at(q).down().to((q[0], 0)).label('R31\n6k8', loc='bot')); gnd(d, (q[0], 0))
    d.add(elm.Schottky().at(q).up().to((q[0], 9)).label('D6\nBAT54WS', loc='bot'))
    d.add(elm.Vdd().at((q[0], 9)).label('+3V3'))
    d.add(R().at((q[0] + 1, q[1])).right().to((q[0] + 4, q[1])).label('R33 1k'))
    wire(d, (q[0] + 4, q[1]), (q[0] + 4.5, q[1]))
    cmp_ = d.add(elm.Opamp(leads=True).at((q[0] + 4.5, q[1])).anchor('in2').right()
                 .label('U8\nTLV7031', loc='center', ofst=(-.4, 0)))
    d.add(elm.Line().at(cmp_.out).right(1))
    d.add(elm.Dot(open=True).label('IO38 (RX,\ninverted)', loc='right'))
    k = (cmp_.in1[0] - .5, cmp_.in1[1])
    wire(d, cmp_.in1, k, (k[0], 8.5))
    d.add(elm.Dot().at((k[0], 8.5)))
    d.add(elm.Capacitor().at((k[0], 8.5)).right().to((k[0] + 2.5, 8.5)).label('C23 1 µF'))
    wire(d, (k[0] + 2.5, 8.5), (k[0] + 2.5, 8)); gnd(d, (k[0] + 2.5, 8))
    d.add(R().at((k[0], 8.5)).left().to((k[0] - 2.5, 8.5)).label('R34 10k', loc='bot'))
    d.add(elm.Dot(open=True).at((k[0] - 2.5, 8.5)).label('IO40 (PWM)', loc='top'))
    d.add(elm.Dot().at((q[0] + 1, q[1])))
    wire(d, (q[0] + 1, q[1]), (q[0] + 1, 2))
    d.add(R().at((q[0] + 1, 2)).right().to((q[0] + 4.5, 2)).label('R32 1k'))
    d.add(elm.Dot(open=True).at((q[0] + 4.5, 2)).label('MCP3428 CH3', loc='right'))
    return d


def slave():
    d = drawing()
    P, N = 7, -1                                    # internal rails of the slave
    L_, T_, Rt, B_ = (5, 3), (7, 5), (9, 3), (7, 1)  # bridge corners
    d.add(elm.Dot(open=True).at((0, 3)).label('A', loc='left'))
    d.add(R().at((0, 3)).right().to(L_).label('215 Ω'))
    d.add(elm.Dot(open=True).at((0, -2.5)).label('B', loc='left'))
    d.add(R().at((0, -2.5)).right().to((5, -2.5)).label('215 Ω', loc='bot'))
    wire(d, (5, -2.5), (10, -2.5), (10, 3), Rt)
    d.add(elm.Diode().at(L_).to(T_))
    d.add(elm.Diode().at(Rt).to(T_))
    d.add(elm.Diode().at(B_).to(L_))
    d.add(elm.Diode().at(B_).to(Rt))
    d.add(elm.Label().at((7, 3)).label('bridge'))
    wire(d, T_, (7, P), (22, P))
    wire(d, B_, (7, N), (22, N))
    for x, txt in ((12, 'I_Q\n1.5 mA'), (15, 'I_MOD 11-20 mA\nwhile TXD = 0')):
        d.add(elm.Dot().at((x, P))); d.add(elm.Dot().at((x, N)))
        d.add(elm.SourceI().at((x, P)).down().to((x, N)).label(txt, loc='bot'))
    d.add(elm.Dot().at((18, P)))
    d.add(elm.Diode().at((18, P)).down().to((18, 4)).label('peak', loc='bot'))
    d.add(elm.Dot().at((18, 4)))
    d.add(elm.Capacitor().at((18, 4)).down().to((18, N)).label('1 µF', loc='bot'))
    d.add(elm.Dot().at((18, N)))
    c = d.add(elm.Opamp(leads=True).flip().at((22, P - 1.5)).anchor('in2').right()
              .label('receiver', loc='center', ofst=(-.4, 0)))
    wire(d, (22, P), (22, c.in2[1]), c.in2)
    d.add(elm.SourceV().at((18, 4)).right().to((21, 4)).reverse().label('6.85 V'))
    wire(d, (21, 4), (21.5, 4), (21.5, c.in1[1]), c.in1)
    d.add(elm.Line().at(c.out).right(1))
    d.add(elm.Dot(open=True).label('RXD', loc='right'))
    return d


def cable():
    d = drawing()
    d.add(elm.Dot(open=True).at((0, 3)).label('MBus+', loc='left'))
    d.add(elm.Dot(open=True).at((0, 0)).label('MBus−', loc='left'))
    d.add(R().at((0, 3)).right().label('R/10'))
    d.add(elm.Inductor().right().label('L/10'))
    d.add(elm.Line().right(1)); d.add(elm.Dot())
    x = d.here[0]
    d.add(elm.Line().right(1))
    d.add(R().at((0, 0)).right().label('R/10', loc='bot'))
    d.add(elm.Line().right().to((x, 0))); d.add(elm.Dot())
    d.add(elm.Line().right(1))
    d.add(elm.Capacitor().at((x, 3)).down().to((x, 0)).label('C/5', loc='bot'))
    d.add(elm.Label().at((x + 2, 1.5)).label('× 5 sections\n350 m: R = 29 Ω, C = 180 nF, L = 200 µH\n10 m: R = 0.8 Ω, C = 1 nF, L = 6 µH', halign='left'))
    return d


if __name__ == '__main__':
    for name, fn in (('master', master), ('master-orig', lambda: master(orig=True)), ('receiver', receiver),
                     ('slave', slave), ('cable', cable)):
        d = fn()
        d.save(str(IMG / f'sch-{name}.svg'))
        print('wrote', IMG / f'sch-{name}.svg')
