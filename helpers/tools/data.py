"""Serialize the values in src without evaluating any wave, camera or audio formulas."""
from pathlib import Path
import json
import hashlib
import struct

# The luma channel of NASA's 2019 LROC map, stored as portable graymap.
moon=Path("src/lroc.pgm").read_bytes()
if hashlib.sha256(moon).hexdigest()!="6cc00037edba42f6b74ac1a5ff590dc3131d5dffc88227e04587aa2e6762914b":
    raise ValueError("unexpected lunar map")
Path("out/objects/lroc.bin").write_bytes(moon[16:])

params=json.loads(Path("src/parameters.json").read_text())
with open("out/objects/params.bin","wb") as settings:
    for name,size in [("camera",20),("gesture",14),("surf",18),("palette",60),
                      ("emitters",32),("listen",13),("space",9),("volume",2),
                      ("dispersion",4),("spectra",4)]:
        settings.write(struct.pack(f"<{size}f",*params[name]))
    settings.write(struct.pack("<4d",*params["rotations"]))
    settings.write(struct.pack("<18f",*params["spray"]))
    settings.write(struct.pack("<2f",*params["home"]))
    settings.write(struct.pack("<84f",*params["moon"]))
    settings.write(struct.pack("<2f",*params["transition"]))
    settings.write(struct.pack("<60f",*params["twilight"]))
    settings.write(struct.pack("<32f",*params["capillary"]))
    settings.write(struct.pack("<96f",*params["dive"]))
    settings.write(struct.pack("<40f",*params["optics"]))
    settings.write(struct.pack("<64f",*params["wetmix"]))
    settings.write(struct.pack("<140f",*params["plume"]))
    settings.write(struct.pack("<2f",*params["ear"]))

rows=[row.split() for row in Path("src/modes.tsv").read_text().splitlines()
      if row.strip() and not row.startswith("#")]
if len(rows)!=1024: raise ValueError("Expected two sets of 512 modes")
with open("out/objects/modes.bin","wb") as data:
    for band in [rows[:512],rows[512:]]:
        used=set()
        for ix,iz,amplitude,phase in band:
            key=int(ix),int(iz)
            if key in used or not all(-128<=a<=127 for a in key):
                raise ValueError(f"Invalid frequency index {key}")
            used.add(key)
            data.write(struct.pack("<iiff",*key,float(amplitude),float(phase)))
