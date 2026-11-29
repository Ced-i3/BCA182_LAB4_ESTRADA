# SmartGuard feature specification, version 1

Input is one reviewed, non-overlapping window of exactly 100 schema 3 samples at nominal 50 Hz. Each sample is `[ax_g, ay_g, az_g, gx_dps, gy_dps, gz_dps]`; acceleration is in g and angular rate is in degrees/s. Values are uncalibrated, include gravity, and use the orientation and scaling of the collection firmware. The capture tool converts the firmware's integer millig and millidegrees/s to g and degrees/s. No normalization, standardization, gravity removal or learned preprocessing is applied.

The fixed feature order is below. For an axis sequence `x[0..99]`, mean is `sum(x)/100`; population standard deviation is `sqrt(sum((x-mean)^2)/100)`; range is `max(x)-min(x)`. Acceleration axis features use g; gyro axis features use degrees/s.

1. `ax_g_mean`, `ax_g_std`, `ax_g_range`
2. `ay_g_mean`, `ay_g_std`, `ay_g_range`
3. `az_g_mean`, `az_g_std`, `az_g_range`
4. `gx_dps_mean`, `gx_dps_std`, `gx_dps_range`
5. `gy_dps_mean`, `gy_dps_std`, `gy_dps_range`
6. `gz_dps_mean`, `gz_dps_std`, `gz_dps_range`
7. `gyro_magnitude_mean`: `sum(sqrt(gx[i]^2 + gy[i]^2 + gz[i]^2))/100`, degrees/s.
8. `accel_change_mean`: `sum(i=1..99, sqrt((ax[i]-ax[i-1])^2 + (ay[i]-ay[i-1])^2 + (az[i]-az[i-1])^2))/99`, g per sample transition, not g/s.

The ordered list has 20 features. The frozen tree uses only `az_g_range` and `ax_g_std`; the baseline uses `gyro_magnitude_mean`. All candidates were fixed before held-out evaluation. Session IDs, trial IDs, timestamps, split and class labels are never predictive inputs.

The reference feature extractor computes Python floating-point values and casts the resulting vector to IEEE-754 `float32` before scikit-learn inference. Tree comparisons use `<=` against the stored double-precision thresholds. For Phase 5, implement the selected features and tree in C, define accumulation and threshold precision explicitly, and compare a representative set of window features and predictions against this reference, especially near thresholds. Equivalent MCU arithmetic, stack use and latency have not been established.
