"""Small deterministic feature set for 100 six-axis samples."""
import math

AXES = ('ax_g', 'ay_g', 'az_g', 'gx_dps', 'gy_dps', 'gz_dps')
FEATURE_NAMES = tuple(f'{axis}_{stat}' for axis in AXES for stat in ('mean', 'std', 'range')) + ('gyro_magnitude_mean', 'accel_change_mean')

def extract_features(samples):
    if len(samples) != 100 or any(len(row) != 6 for row in samples):
        raise ValueError('expected exactly 100 samples of six axes')
    rows = [[float(v) for v in row] for row in samples]
    if any(not math.isfinite(v) for row in rows for v in row):
        raise ValueError('samples must be finite')
    values = []
    for axis in range(6):
        column = [row[axis] for row in rows]
        mean = sum(column) / 100
        values.extend((mean, math.sqrt(sum((v-mean)**2 for v in column) / 100), max(column)-min(column)))
    values.append(sum(math.sqrt(sum(row[i]**2 for i in (3,4,5))) for row in rows) / 100)
    values.append(sum(math.sqrt(sum((rows[j][i]-rows[j-1][i])**2 for i in range(3))) for j in range(1,100)) / 99)
    return values
