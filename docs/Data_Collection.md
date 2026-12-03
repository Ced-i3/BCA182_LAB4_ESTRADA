# Private IMU data collection

The ±1000 degrees/s and ±4 g collection revision passed the stationary and realistic-handling benchmarks documented in [Phase 3A range verification](Phase3A_Range_Verification.md). Obtain explicit approval before uploading any modified firmware with `pio run -e collection -t upload`. The default `black_f407zg` environment builds diagnostic firmware.

The previous collection firmware was physically benchmarked: 3,501 stationary and 2,000 movement records, 20 ms reported intervals, about 4 ms read duration, zero new runtime queue drops or missed slots, four startup skipped slots, and observed gyro clipping at ±250 degrees/s. These user-reported results apply only to the earlier firmware. The device tick resolution was 1 ms; they do not establish IMU conversion freshness or the revised firmware's behavior.

The previous Phase 3A revision (±500 degrees/s, ±2 g) was tested on the RT-Spark: 6,001 stationary records passed validation and 2,250 movement records failed. Both captures reported 20 ms intervals, 5 ms reads, and no missed slots, queue drops, UART errors or not-ready samples. Movement produced 42 gyro near-limit records, 15 acceleration near-limit records, and near-limit readings in 10 of 22 complete windows. Gyro reached approximately ±500 degrees/s and acceleration approximately ±2 g. These measurements have 1 ms tick resolution and apply to the prior revision only.

The new firmware writes and checks SMPLRT_DIV=9, CONFIG=4, GYRO_CONFIG=0x10, ACCEL_CONFIG=0x08, ACCEL_CONFIG2=4, INT_PIN_CFG bit 4=0, and INT_ENABLE bit 0=1. With FCHOICE=0 the nominal sensor output is 1000/(1+9)=100 Hz; gyro DLPF is 20 Hz, gyro range ±1000 degrees/s (32.8 LSB per degree/s), and acceleration ±4 g (8192 LSB/g). Register values are checked during initialization, not continuously. See the [TDK ICM-20608-G register map](https://invensense.tdk.com/wp-content/uploads/2015/03/RM-000030-v1.0.pdf) and [product specification](https://product.tdk.com/system/files/dam/doc/product/sensor/mortion-inertial/imu/data_sheet/ds-000081-v1.01.pdf).

Schema 3 records include both ranges, firmware/schema version, nominal IMU rate, filter codes, divider and cumulative UART failures. The host rejects a schema or configuration mismatch. Schema 2 retains ±500 degrees/s and ±2 g; schema 1 retains ±250 degrees/s and ±2 g and is rejected for training acceptance because it lacks freshness evidence. Validation rejects sessions containing a value at or above 98% of the applicable axis range, including complete windows containing such readings. This is a conservative quality gate and cannot detect all analog clipping. If future stress tests clip, assess whether the movements represent intended product use before changing ranges again.

An OK sample requires the data-ready bit before its burst read; a not-ready or bus failure is recorded with nonzero status. The status bit is cleared on status read and only indicates one or more updates since its previous read: it cannot count updates, establish exact conversion time, or independently verify the output rate. Identical consecutive values alone do not prove staleness.

Initialization occurs before the periodic schedule. Initialization faults and recovery faults are transmitted as invalid records; recovery restarts the schedule. Queue drops and UART failures are cumulative counters, observed on a subsequent successfully transmitted record. Failure of the last record or persistent link failure cannot be reported over that same failed link. The serial task owns UART and never blocks the sampling task, but 64 records cannot absorb indefinite congestion.

## Architecture and acceptance

A 1 kHz FreeRTOS tick schedules IMU reads with `vTaskDelayUntil` every 20 ms (nominal 50 Hz). The acquisition task alone owns the PF1/PF0 software-I2C bus and puts records into a 64-entry queue without waiting. A lower-priority UART task formats and sends records; this decouples serial blocking from sensor acquisition, but cannot guarantee throughput. Sequence numbers, device tick read-start timestamps, read duration, scheduling lateness, skipped-slot totals, queue-drop totals, status and WHO_AM_I accompany the six axes. Failed readings carry nonzero status and must never be treated as samples. The logger sends milli-g and milli-degrees/s; the capture script converts to g and degrees/s. No calibration or gravity compensation is applied. The 1 ms tick is not a high-resolution instrument and timestamps describe transaction start, not the IMU conversion instant. UART errors may corrupt/drop records and are caught as malformed data or sequence gaps; terminal loss after the last received record cannot be inferred solely from sequence numbers.

AP3216C remains available in the existing diagnostics firmware but is deliberately not polled in collection mode: its multiple transactions share the same software bus and may disturb IMU timing. Neither effective IMU output rate nor sensor freshness has been verified. Collection mode does not use a data-ready interrupt or FIFO. Before accepting 50 Hz, obtain approval to flash, run a representative long capture including movement and worst-case serial load, validate all records, measure min/max/mean intervals and jitter, max read/lateness, missing counts and queue drops; inspect IMU output configuration and use a logic analyzer or independent timer if finer timing is needed. Initial gate: every interval 18–22 ms, lateness <=2 ms, read duration <20 ms, no missed slots, drops, invalid statuses or corrupted records. These are proposed gates, not measured results. If they fail, reject the session and lower the rate or redesign the bus; do not relabel it as 50 Hz.

## Prepare and benchmark

1. Secure the powered board to the lunchbox/item with a stable mount; prevent loose cables, short circuits and unsafe movement. Keep the orientation fixed within a session and document changes anonymously. No user names or private identifiers in trial IDs or recordings.
2. Install host dependency in your chosen Python environment: `python -m pip install -r tools/requirements.txt`. Close other serial monitors. Build with `pio run -e collection`. Upload only after explicit approval.
3. Run a benchmark capture, for example `python tools/capture_session.py --port COM4 --label STATIONARY --split train --trial benchmark01 --seconds 120`. Start only when the tool prints `Recording ... begin now`. It saves under ignored `data/sessions/<random-session-id>/`, creating `metadata.json` and `samples.csv` without overwriting prior sessions. Use `benchmark` in benchmark trial IDs and keep those recordings outside the final dataset. The validator excludes any trial ID containing `benchmark`, or metadata with `purpose` set to `benchmark`, from dataset minimum totals even if it passes quality checks.
4. Run `python tools/validate_sessions.py data/sessions/<session-id>`. It reports measured tick-based interval min/max/mean, estimated rate, maximum jitter/read time/lateness, and rejects bad status, identity, gaps, counter changes, out-of-range values or malformed records. Investigate every failure before collecting training data. Actual physical rate and sensor freshness still require independent confirmation.

## Collection protocol

Classes are STATIONARY (undisturbed), MINOR_DISTURBANCE (small taps/vibrations, no significant displacement), and SIGNIFICANT_MOVEMENT (safe lifting, tilting, sliding or carrying). Define safe repeatable actions and vary surfaces, placements and trials without changing labels midway through a session. Do not perform hazardous movements or expose personal details. Label each recording at capture; never infer labels afterward from model predictions. Keep orientation, sensor configuration, item/mount and any meaningful anonymous environmental notes in a private lab notebook.

Use **2-second windows, 100 samples at nominal 50 Hz, no overlap**. For each class plan at least three independent 22-second training sessions (up to 33 complete windows) and two independent 12-second held-out test sessions (up to 12 complete windows). Collect extra because startup, invalid records or partial windows may be discarded. Assign split **before** capture; train and test must come from separate independent recording sessions/trials, ideally on separate occasions with varied conditions. Never split adjacent windows of one session across train/test, and do not copy or duplicate recordings. This is a minimum plan, not evidence that enough independent data exists or that generalization will be adequate.

Example (repeat with distinct anonymous trial IDs and `--split test` for held-out trials):

```
python tools/capture_session.py --port COM4 --label MINOR_DISTURBANCE --split train --trial minor_train_01 --seconds 22
```

Every dataset session must have a private `window_review.json`, created after the operator reviews the 1-based, non-overlapping windows. An unreviewed session contributes no windows. For example, after confirming that only windows 2 through 9 match the preassigned label:

```
python tools/review_session.py data/sessions/<session-id> --accept 2,3,4,5,6,7,8,9
```

Use `--accept none` to exclude the entire session. Never infer an action label solely from technical validation; exclude uncertain windows. Review files are private and are not overwritten by this command. The validator currently rejects an entire session on a technical error, even if only one window is affected. Incomplete trailing windows are ignored.

Run validation on the intended dataset sessions together to detect repeated IDs/trials and byte-identical accepted windows. The following example selects the trial prefixes used for the current dataset and omits benchmark sessions:

```
$sessions = @(Get-ChildItem data/sessions -Directory | Where-Object { $m = Get-Content -Raw (Join-Path $_.FullName 'metadata.json') | ConvertFrom-Json; $m.trial_id -match '^(stationary|minor|significant)_(train|test)_' } | ForEach-Object { $_.FullName })
python tools/validate_sessions.py --require-minimums @sessions
```

Validation counts only sessions that pass; incomplete trailing windows are ignored. Different trial IDs are an operator assertion, not proof of independence; byte-hash checks cannot detect near duplicates or leakage from adjacent trials. Manually enforce separation and review action labels. Only accepted sessions should be used later. The scripts create no training data by themselves and do not train a model.

## Phase 3B reviewed collection

The current private schema 3 dataset has the following reviewed counts. Each contributing session is a distinct recording and trial ID; this does not prove statistical independence.

| Class | Training windows / sessions | Test windows / sessions |
| --- | ---: | ---: |
| STATIONARY | 48 / 4 | 24 / 2 |
| MINOR_DISTURBANCE | 40 / 4 | 16 / 2 |
| SIGNIFICANT_MOVEMENT | 40 / 4 | 16 / 2 |

The aggregate has 184 accepted and 48 excluded complete windows across 20 recorded session attempts, including two fully excluded minor-disturbance attempts. One was uncertain; the other was preassigned minor disturbance but the operator later reported that the item was stationary. Its original label, raw data and review correction are retained privately; none of its windows are counted. Benchmark recordings are excluded. Counts are based on operator review and technical checks, not independent observation of every label.

The reviewed dataset's 23,220 rows all reported sensor status 0, missed/drop/UART counters 0, 20 ms between successive recorded samples, maximum 5 ms read time and maximum 0 ms lateness on the 1 ms device tick. These figures do not establish exact physical timing or conversion rate. Movement test sessions were recorded on a different date from their training sessions; stationary train and test sessions were collected on the same date close together. Actual independence, varied conditions and near-duplicate avoidance cannot be proved by identifiers or exact-window hashes. A model was subsequently trained and evaluated; see [Phase 4](Phase4_Training_Report.md). Gather more varied trials before making broad generalization claims.
