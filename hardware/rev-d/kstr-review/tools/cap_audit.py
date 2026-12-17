"""Screen parallel capacitors using a placement-aware series RLC network.

This is a linear small-signal screening model, not an extracted PDN or a
substitute for impedance measurement. Input: KiCad XML netlist and footprint
centres. Output: CSV of impedance maxima, 10 kHz to 100 MHz.
"""
import csv
import math
import sys
import xml.etree.ElementTree as ET
from collections import defaultdict

import numpy as np
from scipy.signal import find_peaks


NETLIST, PLACEMENTS, OUTPUT = sys.argv[1:4]
root = ET.parse(NETLIST).getroot()
components = {c.get("ref"): c for c in root.find("components")}
positions = {}
with open(PLACEMENTS, newline="") as source:
    for row in csv.DictReader(source):
        positions[row["reference"]] = (float(row["x_mm"]), float(row["y_mm"]))

endpoints = defaultdict(list)
for net in root.find("nets"):
    for node in net:
        ref = node.get("ref", "")
        if ref.startswith("C") and ref in components:
            endpoints[ref].append(net.get("name"))
groups = defaultdict(list)
for ref, pair in endpoints.items():
    if len(pair) == 2:
        groups[tuple(sorted(pair))].append(ref)

# C effective at operating DC bias, ESR at about self-resonance, ESL package.
# MPN-specific nominal values are in the netlist/BOM. Effective C, ESR, ESL,
# and trace inductance are stated engineering assumptions, with ranges in the
# accompanying report. Electrolytic 0.18 ohm is Panasonic's 100 kHz impedance
# ceiling, so it is a conservative proxy for ESR at that frequency.
def params(ref, value):
    if "220u 50V" in value:
        return 220e-6, .18, 8e-9, "electrolytic"
    if "680n 100V" in value:
        return 450e-9, .025, 1.2e-9, "X7R"
    if "22u 25V" in value:
        return 12e-6, .012, 1.2e-9, "X5R"
    if "10u 50V" in value:
        return 3e-6, .012, 1.2e-9, "X5R"
    if "10u" in value:
        return 5e-6, .012, 0.9e-9, "X5R"
    if "1u 25V" in value:
        return .8e-6, .025, .65e-9, "X7R"
    if "100n 50V" in value:
        return 60e-9 if ref.startswith("C1") or ref.startswith("C2") or ref.startswith("C3") else 95e-9, .03, .55e-9, "X7R"
    if "100n" in value:
        return 95e-9, .03, .55e-9, "X7R"
    if "1n" in value:
        return 1e-9, .04, .5e-9, "C0G"
    if "330n 50V" in value:
        return 120e-9, .04, .55e-9, "X7R"
    return None


def target(name, refs):
    if name == "PV24":
        return None  # evaluated at each power IC below
    if name in ("A5V", "V3V3") or "Codec and analogue" in name or name == "VCOMAD":
        return positions["U4"]
    if name == "V5":
        return positions["U7"]
    # Speaker-port capacitors sit after the LC output filter; assess at the
    # pair's midpoint, with the nominal speaker damping in parallel.
    points = [positions[r] for r in refs]
    return (sum(x for x, _ in points) / len(points), sum(y for _, y in points) / len(points))


def evaluate(refs, center, speaker=False):
    freq = np.geomspace(1e4, 1e8, 12000)
    omega = 2 * np.pi * freq
    admittance = np.zeros_like(freq, dtype=complex)
    models = []
    for ref in refs:
        comp = components[ref]
        if comp.find("property[@name='dnp']") is not None:
            continue
        model = params(ref, comp.findtext("value"))
        if model is None:
            continue
        c, esr, esl, kind = model
        x, y = positions[ref]
        # 0.35 nH/mm loop inductance for a routed/plane return is an assumed
        # first-order value. The shared plane impedance is not extracted.
        distance = math.hypot(x - center[0], y - center[1])
        inductance = esl + distance * .35e-9
        z = esr + 1j * (omega * inductance - 1 / (omega * c))
        admittance += 1 / z
        models.append((ref, kind, distance))
    raw_z_abs = np.abs(1 / admittance)
    raw_peaks, _ = find_peaks(raw_z_abs)
    raw_peaks = [i for i in raw_peaks if 2e4 < freq[i] < 8e7]
    raw_ix = max(raw_peaks, key=lambda i: raw_z_abs[i]) if raw_peaks else None
    raw_mhz = freq[raw_ix] / 1e6 if raw_ix is not None else 0
    raw_ohm = raw_z_abs[raw_ix] if raw_ix is not None else 0
    if speaker:
        admittance += 1 / 4.0  # four-ohm load damps the port at the terminals
    z_abs = np.abs(1 / admittance)
    peaks, _ = find_peaks(z_abs)
    peaks = [i for i in peaks if 2e4 < freq[i] < 8e7]
    if peaks:
        ix = max(peaks, key=lambda i: z_abs[i])
        peak_mhz, peak_ohm = freq[ix] / 1e6, z_abs[ix]
    else:
        peak_mhz = peak_ohm = 0
    at_400k = z_abs[np.argmin(abs(freq - 400e3))]
    at_20k = z_abs[np.argmin(abs(freq - 20e3))]
    return peak_mhz, peak_ohm, raw_mhz, raw_ohm, at_400k, at_20k, models


rows = []
for pair, refs in sorted(groups.items()):
    ceramics = [r for r in refs if (p := params(r, components[r].findtext("value"))) and p[3] != "electrolytic"]
    if len(ceramics) < 2 or len({components[r].findtext("value") for r in ceramics}) < 2:
        continue
    name = pair[0] if pair[1] == "PGND" else pair[1]
    if name == "V5":  # both are nominal 10 uF despite different voltage markings
        continue
    if name == "PV24":
        for stage in (1, 2, 3):
            # Explicit list avoids conflating distant stages across the plane.
            local = [f"C{stage*100+n}" for n in range(17, 23)]
            peak = evaluate(local, positions[f"U{stage}"])
            rows.append([f"PV24/U{stage}", " ".join(local), *peak[:6], "electrolytic ESR and distributed plane"])
        continue
    peak = evaluate(refs, target(name, refs), "SPK" in name)
    rows.append([name, " ".join(refs), *peak[:6], "4 ohm speaker" if "SPK" in name else "none explicit"])

with open(OUTPUT, "w", newline="") as out:
    writer = csv.writer(out)
    writer.writerow(["net", "capacitors", "loaded_peak_MHz", "loaded_peak_ohm", "cap_peak_MHz", "cap_peak_ohm", "Z_400k_ohm", "Z_20k_ohm", "damping"])
    for row in rows:
        writer.writerow([row[0], row[1], *(f"{v:.4g}" for v in row[2:8]), row[8]])
