#!/usr/bin/env python3
"""
bake_hrir.py — convert one MARL-NYU subject .mat into the flat binary the plugin bakes.

The plugin never parses .mat at runtime; this offline step produces a compact
little-endian float32 blob that is embedded via juce_add_binary_data and read by
HrirDatabase.

Binary format (all little-endian):

    char   magic[4]      "SPH1"
    uint32 numPoints
    uint32 irLength      (512 for LISTEN)
    uint32 sampleRate    (44100 for LISTEN)
    repeat numPoints times:
        float32 azimuth      (deg; 0=front, +90=right, -90=left, +-180=back)
        float32 elevation    (deg; +90=above)
        float32 L[irLength]  (left-ear HRIR)
        float32 R[irLength]  (right-ear HRIR)

Note on ITD: in the LISTEN subset the interaural delay is baked into the L/R
waveforms and the .mat ITD field is 0, so it is NOT stored here. Any delay needed
for artifact-free interpolation is re-derived from the waveforms (see PLAN.md).

Usage:
    python3 bake_hrir.py <subject.mat> <output.bin>
    python3 bake_hrir.py ../materials/marl_nyu/HRIRrepository/S001_marl-nyu.mat \
                         ../assets/hrir_S001.bin
"""
import struct
import sys
import numpy as np
import scipy.io as sio

MAGIC = b"SPH1"


def load_points(mat_path):
    m = sio.loadmat(mat_path, squeeze_me=True, struct_as_record=False)
    data, specs = m["data"], m["specs"]
    fs = int(specs.sampleRate)

    pts = []
    ir_len = None
    for d in data:
        ir = np.asarray(d.IR, dtype=np.float64)  # (N, 2): col0 = L, col1 = R
        if ir.ndim != 2 or ir.shape[1] != 2:
            raise ValueError(f"unexpected IR shape {ir.shape} at az={d.azimuth} el={d.elevation}")
        if ir_len is None:
            ir_len = ir.shape[0]
        elif ir.shape[0] != ir_len:
            raise ValueError(f"ragged IR length {ir.shape[0]} != {ir_len}")
        pts.append((float(d.azimuth), float(d.elevation),
                    ir[:, 0].astype(np.float32), ir[:, 1].astype(np.float32)))
    return pts, ir_len, fs, str(specs.database), str(specs.subjectName)


def write_blob(out_path, pts, ir_len, fs):
    with open(out_path, "wb") as f:
        f.write(MAGIC)
        f.write(struct.pack("<III", len(pts), ir_len, fs))
        for az, el, L, R in pts:
            f.write(struct.pack("<ff", az, el))
            f.write(L.tobytes())
            f.write(R.tobytes())


def verify_roundtrip(out_path, pts, ir_len, fs):
    """Read the blob back and assert it matches the source arrays exactly."""
    with open(out_path, "rb") as f:
        assert f.read(4) == MAGIC, "bad magic"
        n, L, s = struct.unpack("<III", f.read(12))
        assert (n, L, s) == (len(pts), ir_len, fs), (n, L, s)
        for i, (az, el, Lsrc, Rsrc) in enumerate(pts):
            a, e = struct.unpack("<ff", f.read(8))
            Lb = np.frombuffer(f.read(4 * ir_len), dtype="<f4")
            Rb = np.frombuffer(f.read(4 * ir_len), dtype="<f4")
            assert abs(a - az) < 1e-4 and abs(e - el) < 1e-4, (i, a, e)
            assert np.array_equal(Lb, Lsrc) and np.array_equal(Rb, Rsrc), i
        assert f.read(1) == b"", "trailing bytes"


def main():
    if len(sys.argv) != 3:
        print(__doc__)
        sys.exit(1)
    mat_path, out_path = sys.argv[1], sys.argv[2]

    pts, ir_len, fs, db, subj = load_points(mat_path)
    write_blob(out_path, pts, ir_len, fs)
    verify_roundtrip(out_path, pts, ir_len, fs)

    import os
    size = os.path.getsize(out_path)
    els = sorted({e for _, e, _, _ in pts})
    print(f"baked {out_path}")
    print(f"  database={db}  subject={subj}  fs={fs}  irLength={ir_len}")
    print(f"  points={len(pts)}  elevations={els}")
    print(f"  size={size} bytes ({size/1024:.1f} KiB)")
    print("  round-trip verify: OK")


if __name__ == "__main__":
    main()
