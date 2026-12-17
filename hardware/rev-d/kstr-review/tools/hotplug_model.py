"""Bounded first-millisecond cable/TVS hot-plug screen, not a SPICE model.

GST160A24 output capacitor and cable parasitics are not specified by the
adapter maker. Sweep plausible values; measured adapter/cable data must replace
them before claiming a protection margin. Voltage samples are reported at
J6 (after cable), U10 IN (after F1 and Q1), and PV24 (current-limited 1320 uF).
"""
import csv
import itertools
import sys

import numpy as np
from scipy.integrate import solve_ivp


out = sys.argv[1]
rows = []
for cs, cable_l, cable_r, v0 in itertools.product(
    (470e-6, 1000e-6, 2200e-6), (1e-6, 2e-6), (0.10, 0.30), (24.0, 24.72)
):
    # SMBJ26CA: 28.9--31.9 V breakdown and 42.1 V at 14.3 A. 0.82 ohm
    # tangent approximates a max-voltage part; using 31.9 V is pessimistic.
    # 0.7 uF C620 accounts for MLCC bias; Rp includes Q1/F1 copper/contact.
    cb, rp, vbr, rd = .7e-6, .05, 31.9, .82

    def rhs(t, state):
        vs, i, vb, vp = state
        vfree = vb + i * rp
        if vfree <= vbr:
            vt = vfree
            itvs = 0.0
        else:
            # i = (vt-vb)/rp + (vt-vbr)/rd
            vt = (i + vb / rp + vbr / rd) / (1 / rp + 1 / rd)
            itvs = (vt - vbr) / rd
        # PGOOD is low at startup, so TPS26631 permits 1x IOL, not its 2x
        # post-PGOOD pulse. 5.56 A is still pessimistic versus dV/dT ramp.
        ipass = min(5.56, max(0.0, (vt - vp) / .20))
        return [-i / cs, (vs - i * cable_r - vt) / cable_l,
                (i - itvs - ipass) / cb, ipass / .00132]

    t = np.linspace(0, .001, 10001)
    sol = solve_ivp(rhs, (0, t[-1]), (v0, 0, 0, 0), t_eval=t,
                    max_step=0.1e-6, rtol=2e-6, atol=1e-8)
    if not sol.success:
        raise RuntimeError(sol.message)
    vs, current, vb, vp = sol.y
    vt = np.where(vb + current * rp <= vbr, vb + current * rp,
                  (current + vb / rp + vbr / rd) / (1 / rp + 1 / rd))
    itvs = np.maximum(0, (vt - vbr) / rd)
    energy = np.trapezoid(vt * itvs, t)
    rows.append((cs * 1e6, cable_l * 1e6, cable_r, v0,
                 max(vt + current * .02), max(vt), max(vb), max(vp),
                 max(current), max(itvs), energy))

with open(out, "w", newline="") as f:
    writer = csv.writer(f)
    writer.writerow(("adapter_C_uF", "cable_L_uH", "cable_R_ohm", "source_V",
                     "J6_peak_V", "TVS_peak_V", "U10_IN_peak_V", "PV24_peak_V",
                     "cable_peak_A", "TVS_peak_A", "TVS_energy_J"))
    writer.writerows(tuple(f"{v:.6g}" for v in row) for row in rows)

for ix in (4, 5, 6, 7, 8, 9, 10):
    print(("J6 V", "TVS V", "U10 V", "PV24 V", "cable A", "TVS A", "TVS J")[ix-4],
          max(row[ix] for row in rows))
