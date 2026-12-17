"""PV24 local RLC and inner-plane capacitance sensitivity screen."""
import csv
import math
import sys

import numpy as np
from scipy.signal import find_peaks

positions = {}
with open(sys.argv[1], newline="") as f:
    for row in csv.DictReader(f):
        positions[row["reference"]] = (float(row["x_mm"]), float(row["y_mm"]))

f = np.geomspace(1e4, 1e8, 12000)
w = 2*np.pi*f
area_mm2 = (153 - 6) * (104 - 59)
eps0 = 8.8541878128e-12

def peak(stage, plane_c, plane_esl, small_c=1e-9, small_esr=.04, damper=None):
    ux, uy = positions[f"U{stage}"]
    y = np.zeros(f.shape, complex)
    for n in range(17, 23):
        ref = f"C{stage*100+n}"
        x, yy = positions[ref]
        if n in (17,20): c,r,l = 220e-6,.18,8e-9
        elif n in (18,21): c,r,l = 60e-9,.03,.55e-9
        else: c,r,l = small_c,small_esr,.5e-9
        l += .35e-9*math.hypot(x-ux,yy-uy)
        y += 1/(r+1j*(w*l-1/(w*c)))
    if plane_c:
        y += 1/(.03+1j*(w*plane_esl-1/(w*plane_c)))
    if damper:
        dc,dr,dl=damper
        y += 1/(dr+1j*(w*dl-1/(w*dc)))
    z=np.abs(1/y)
    ix,_=find_peaks(z)
    ix=[i for i in ix if 2e4<f[i]<1e8]
    ix=max(ix,key=lambda i:z[i]) if ix else np.argmax(z)
    return f[ix]/1e6,z[ix],z[np.argmin(abs(f-400e3))]

print('PV24 plane polygon', area_mm2, 'mm2; In1 PGND overlap is larger')
for name,eps_r,d_mm,portion,lesl in [
    ('no plane',0,1,0,0),
    ('low C / local third',3.5,1.2,1/3,2e-9),
    ('mid / whole overlap',4.0,0.8,1,1e-9),
    ('high C / thin core',4.2,0.1,1,.5e-9),
]:
    c=eps0*eps_r*(area_mm2*1e-6)*portion/(d_mm*1e-3) if eps_r else 0
    print(name, 'plane_C_nF',round(c*1e9,3), 'ESL_nH',round(lesl*1e9,2),
          'peak MHz, ohm, Z400k', tuple(round(x,3) for x in peak(1,c,lesl)))
    if name=='mid / whole overlap':
        for val in (220e-12,470e-12,1e-9):
            print(' small_C_pF',val*1e12, tuple(round(x,3) for x in peak(1,c,lesl,small_c=val)))
        for r in (.2,.5,1.0,2.0,5.0):
            print(' small_ESR_ohm',r,tuple(round(x,3) for x in peak(1,c,lesl,small_esr=r)))
        for l in (.5e-9,1e-9,2e-9,3e-9,4e-9,5e-9,6e-9,8e-9):
            print(' added_10n_1ohm_loop_nH',l*1e9,tuple(round(x,3) for x in peak(1,c,lesl,damper=(10e-9,1.0,l))))
