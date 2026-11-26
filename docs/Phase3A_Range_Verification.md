# Phase 3A range verification

Firmware commit `bf6cec8`, collection environment, was built and uploaded to the RT-Spark through ST-LINK. OpenOCD reported `Programming Finished` and `Verified OK`. COM4 at 115200 baud produced schema 3 records with WHO_AM_I `0xAF`, gyro range 1000 degrees/s, acceleration range 4 g, nominal IMU output 100 Hz, gyro and accelerometer filter codes 4, and divider 9. Range and filter fields describe configuration checked by firmware at initialization; they are not a continuous independent register measurement.

| Measurement | Stationary | Realistic item handling |
| --- | ---: | ---: |
| Records | 6,001 | 3,251 |
| Complete accepted 100-sample windows | 60 | 32 |
| Reported interval min / max / mean | 20 / 20 / 20 ms | 20 / 20 / 20 ms |
| Maximum reported jitter / lateness | 0 / 0 ms | 0 / 0 ms |
| Maximum read duration | 5 ms | 5 ms |
| Fresh / not-ready | 6,001 / 0 | 3,251 / 0 |
| Sensor errors / missed slots / queue drops / UART errors | 0 / 0 / 0 / 0 | 0 / 0 / 0 / 0 |
| Max absolute gyro X / Y / Z (degrees/s) | 1.676 / 0.487 / 0.457 | 317.987 / 211.707 / 208.628 |
| Max absolute acceleration X / Y / Z (g) | 0.033 / 0.026 / 1.002 | 0.707 / 1.408 / 1.482 |
| Gyro / acceleration near-limit records | 0 / 0 | 0 / 0 |
| Complete windows affected by near-limit readings | 0 | 0 |
| Validator | PASS | PASS |

The stationary run was 120 seconds; the realistic-handling run was 65 seconds and involved the operator's gentle lifting, normal tilting, sliding and carrying. The final single record of each run is outside complete non-overlapping windows. Both captures used a 1 ms device tick; 0 ms measured jitter does not imply zero physical jitter. Data-ready status does not independently establish IMU conversion time or rate. The first records were captured after startup (sequences 1309 and 9842); cumulative missed, queue-drop and UART-error counters were zero throughout both captures, but the first acquisition cycles were not directly observed.

No separate faster-movement stress test was performed. The tested realistic handling did not approach the selected limits; this is not a guarantee against saturation in all use. The earlier ±500 degrees/s, ±2 g firmware failed its movement benchmark as described in [Data Collection](Data_Collection.md). Prolonged reliability, worst-case queue behavior, independent timing and calibration remain open. The results support proceeding to Phase 3B dataset planning and controlled collection, subject to those limitations; they do not establish model performance.

The raw benchmark recordings are private and excluded from training and test minimum counts. They are stored separately from `data/sessions`, with metadata `purpose=benchmark`. The validator also excludes trial IDs containing `benchmark` from dataset totals, including earlier benchmark recordings. A benchmark may pass quality validation while contributing zero training or test windows.
