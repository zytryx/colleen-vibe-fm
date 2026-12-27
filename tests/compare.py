# SPDX-License-Identifier: GPL-3.0-or-later
"""compare.py a.raw b.raw   the largest and mean difference of two renderings by same.c, of full scale"""
import sys
import numpy as np
a, b = (np.fromfile(p, "<i4").astype(float) / 8388352 for p in sys.argv[1:3])
assert len(a) == len(b), (len(a), len(b))
d = np.abs(a - b)
print(f"{len(a)} numbers, peak {np.abs(a).max():.3f}; different: {np.count_nonzero(d)}, at most {d.max():.2e}, mean {d.mean():.2e}")
