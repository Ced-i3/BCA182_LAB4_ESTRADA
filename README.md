# SmartGuard — BCA182 Laboratory Activity 4

SmartGuard is an experimental offline personal-item alarm for the RT-Spark STM32F407ZGT6. An onboard ICM20608 measures movement; a trained decision tree runs locally on the STM32 and classifies stationary, minor disturbance and significant movement. When armed, significant movement latches an audible and visual alarm. The project uses STM32Cube HAL, FreeRTOS and PlatformIO.

## Controls and feedback

| Input | Function |
| --- | --- |
| UP | Arm after a valid sensor prediction |
| DOWN | Disarm |
| RIGHT | Acknowledge a latched alarm and return to disarmed |
| LEFT | Toggle diagnostics, including AP3216C light and proximity readings |

The LCD shows the security state and movement classification. In the current product source, disarmed selects matrix OFF; armed and stationary selects dim green; minor disturbance selects an amber animation; alarm selects flashing red/white and the buzzer; fault selects red. An existing physical observation showed some matrix pixels illuminated while DISARMED. The cause and physical counterclockwise direction of the amber animation remain unverified; see [Phase 6 notes](docs/Phase6_Work_In_Progress.md).

## Results and evidence

The project owner reports **60 completed independent physical product trials**, witnessed by the instructor: 20 stationary, 20 minor disturbance and 20 significant movement. The owner reports successful expected responses and operation of the controls, LCD, RGB matrix and buzzer. These are operator-reported observations; individual timestamps and a telemetry-derived trial confusion matrix are not available. See the [evaluation summary](docs/Final_Evaluation_Summary.md) and [laboratory report](docs/Laboratory_Report.md).

The archived held-out ML evaluation reported **92.86% accuracy** for the decision tree and **76.79%** for a training-derived threshold baseline. These are results on held-out dataset windows, separate from the physical product trials. The [Phase 4 report](docs/Phase4_Training_Report.md) explains its threshold-comparison limitation.

A separate serial observation recorded 469 consecutive valid paired on-device inference executions over approximately 15 minutes 36 seconds. Median and p95 computation time were 1.633 ms and 1.634 ms. Median and p95 last-sample-to-result were 6 ms; last-sample-to-UART-completion was 13 ms, measured at 1 ms tick resolution. Minimum reported free heap was 1,560 bytes. Reported invalid-window, missed-slot, queue-drop, UART and sensor/output error counters remained zero during this observation. These values do not include the approximately two-second acquisition window or establish physical alert latency.

## Build and project layout

Install PlatformIO and build the normal integrated product with `pio run -e product`. Upload only with explicit authorization using `pio run -e product -t upload`. The separate `black_f407zg`, `collection` and `inference` environments remain available. `matrix_clear_test` is a bench-only diagnostic that suppresses matrix alarm/fault indications; it is not the product build.

The product uses a 20 ms IMU acquisition schedule and 100-sample, non-overlapping windows. Its frozen tree uses `az_g_range` and `ax_g_std`; the model and exact formulas are in [models/smartguard_tree.json](models/smartguard_tree.json) and [ML Feature Specification](docs/ML_Feature_Specification.md). AP3216C diagnostics share the software-I²C bus with mutex protection and bounded recovery. Private recordings and reviews are excluded from Git via `.gitignore`; the [data collection documentation](docs/Data_Collection.md) describes the procedure.

The prototype has not been shown to generalize across all users, objects, mounting orientations or environments. The previous matrix OFF issue, physical animation direction, sustained control responsiveness, controlled fault injection and an uninterrupted five-minute offline demonstration have not been independently established by the recorded serial observation. See [evaluation summary](docs/Final_Evaluation_Summary.md) for evidence boundaries and remaining work.
