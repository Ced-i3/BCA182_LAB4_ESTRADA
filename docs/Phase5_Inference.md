# Phase 5 on-device inference diagnostics

The `inference` environment is separate from the existing `black_f407zg` and `collection` environments. It is implemented but has **not** been flashed or physically tested. It does not operate the alarm, RGB matrix, LCD or buzzer. Build with `pio run -e inference`; upload only after explicit authorization with `pio run -e inference -t upload`.

## Frozen model and input

The model is `models/smartguard_tree.json`, format 1, SHA-256 `9f1abb6a838f40d8c482ae50a29f6a8b971aafffaf9f5ffbe5c2b6affd35d7f4`. Its class indices are 0 STATIONARY, 1 MINOR_DISTURBANCE, 2 SIGNIFICANT_MOVEMENT; 255 is an invalid diagnostic event, not a prediction. The C tree uses float32 feature inputs promoted to double for the exact stored `<=` thresholds: Z acceleration range `0.02049999963492155` g, then X population standard deviation `0.024368715938180685` g. No model thresholds were selected or changed here.

As in collection, raw ±4 g accelerometer counts are converted by integer `raw*1000/8192` truncating toward zero to millig; feature extraction divides those integers by 1000 in double precision, computes max-minus-min for Z and two-pass population standard deviation for X, and casts each result to float32. This mirrors the recorded schema 3 values and the Python reference. Invalid, near-range, non-ready or I²C-failed samples reset the current partial window; sequence gaps do the same. Only 100 consecutive valid records produce a prediction. Data-ready polling does not independently prove the exact IMU conversion time or count every internal update.

An earlier Python portable comparator let NumPy coerce a double threshold to float32. At both exact float32 values nearest the stored thresholds, that could differ from the documented double-threshold comparison. The helper now explicitly promotes the float32 feature to Python float, matching the C implementation and documented scikit-learn comparison. The frozen model was not changed. All 128 accepted training windows matched in host tests; prior saved Phase 4 held-out metrics were not recomputed in this phase, so their behavior at such a boundary has not been independently reassessed here.

## RTOS and ownership

The acquisition task (priority 3, 512 stack words) alone owns the I²C sensor bus and runs every 20 ms. It checks all accelerometer axes against 3.92 g and all gyroscope axes against 980 degrees/s, rejects lateness above 2 ms, start intervals outside 18–22 ms and reads taking at least 20 ms, and sends samples without blocking to a 64-entry queue. Sensor initialization occurs before periodic timing; failed startup and read faults are reported as invalid records, and I²C errors trigger bounded-period reinitialization attempts. The inference task (priority 2, 768 words) owns its 100-sample X/Z window and computes features and classification. The UART task (priority 1, 512 words) owns UART and consumes an eight-entry result queue. Both queues and tasks use the existing FreeRTOS dynamic heap at startup; inference itself does not allocate memory. Acquisition can preempt feature computation and UART transmission.

An invalid record causes an invalid diagnostic event and resets the window; it never repeats a previous prediction. A sequence discontinuity reports a gap event and discards any partial window. `invalid_windows` counts invalid input/reset events, including invalid samples received when no partial window is open; it is not necessarily a count of disjoint two-second windows. `dropped_windows` counts partial windows discarded on sequence gaps. Sample-queue drops, missed scheduling slots, result-queue drops and gap events are separate cumulative counters. Queue and UART losses at the very end of a failed link cannot necessarily report themselves.

## UART telemetry

The logger emits CSV records at 115200 baud:

`I,window_seq,class,valid_count,az_range_ug,ax_std_ug,invalid_windows,dropped_windows,sample_drops,result_drops,gap_events,missed_slots,duration_cycles,sample_to_result_us,uart_errors,heap_free,heap_min,acquire_stack_words,infer_stack_words,logger_stack_words`

For successful predictions, `T,window_seq,sample_to_uart_complete_us` follows after transmission of the `I` record. Feature values are truncated integer micro-g for display; prediction uses the full float32 features. `duration_cycles` covers feature computation and classification measured with DWT CYCCNT, including any preemption. Convert cycles to microseconds using the actual core clock; the configured nominal clock is 168 MHz and has not been independently measured here. Both sample-to-result and sample-to-UART-complete values use 1 ms tick resolution and measure from the last sample transaction start, not the IMU conversion time. The latter ends after the `I` record transmit completes; it does not include delivery of the `T` record or any physical display/alarm output. Invalid events have no `T` record.

## Hardware verification after approval

1. Secure the board and item, obtain separate permission to upload, and flash only the inference environment. Confirm ST-LINK verify and COM4 output.
2. Capture private UART `I` and `T` lines for at least 50 complete inference executions (more than 100 seconds), including separately annotated stationary, minor disturbance and meaningful movement intervals. Keep this benchmark out of the dataset. Inspect classes and feature values; no label may be assumed without observing the action.
3. Save the raw text under ignored `data/benchmarks/`, then run `python tools/analyze_edge_log.py <private-log> --clock-hz 168000000`. The analyzer requires at least 50 paired, consecutive valid records, rejects nonzero fault/drop counters, and prints median, nearest-rank p95 and maximum for feature/classification duration, sample-to-result and sample-to-UART-complete latency. Its time values remain estimates subject to the clock and tick limitations above.
4. Record minimum heap and each task's stack high-water mark, sample/drop/error counters, actual duration and conditions. Independently check clock and relevant sensor behavior as needed; repeat under representative load and faults before claiming reliability. Compare MCU feature and prediction outputs with reference fixtures, especially threshold-adjacent values.

Host C/Python parity and successful compilation are not evidence of MCU numerical parity, scheduling, stack margins, latency or physical classification performance. The model depends solely on two acceleration axes and can be sensitive to mounting orientation, gravity, item and environment. It is an experimental classifier, not a validated security alarm.

For host parity tests, install the pinned ML requirements and a host Zig compiler; on the development machine `python -m pip install --target .pio/hostcc ziglang==0.17.1` supplies it. Run `python -B -m unittest discover -s tests -v`. The C parity test reports a skip if Zig or the private training sessions are missing; such a skip does not establish parity. No held-out windows are used by the C parity checks.
