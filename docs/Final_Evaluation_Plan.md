# Final laboratory evaluation plan

These are pending product-level checks, not completed results. Record actual times, counts, operator actions, software version and failures. Keep private logs under ignored `data/`.

1. Verify the integrated product on the RT-Spark: all four buttons, LCD, RGB matrix, buzzer, local inference, sensor failures and the diagnostic mode for each verified fitted module. The AP3216C still needs safe integration in the product build. Document any genuinely unavailable module and instructor-approved exception.
2. For each of the three movement classes, perform at least 20 additional independent product trials not used for training or tuning. Assign expected class and alarm behavior before each trial; record observed classification, alarm state, response time and any ambiguous or failed trial. Include false alarms and missed significant movement, and vary realistic conditions.
3. Capture at least 50 paired on-device inference and timing records. Report median and p95 computation time and last-sample-to-output timing separately from the two-second window duration. The Phase 5 measurements are preliminary inference-only evidence; they do not establish integrated alarm response time.
4. Run at least 15 minutes continuously with normal interactions and record skipped samples, queue drops, fault counters, control responsiveness, crashes and false alerts. Measure minimum heap and each task's stack high-water mark, plus whole-firmware flash/RAM and model footprint.
5. Demonstrate at least five uninterrupted minutes of offline on-device inference and local feedback, with internet disconnected. Exercise a safe, controlled fault such as a bad sensor read, document the response and confirm controls remain responsive.
6. Explain privacy, safety, accessibility, model orientation sensitivity, imperfect dataset independence and remaining limitations. Prepare a reproducible build, attribution, report, public source history and live/video demonstration.

Two evidence-led improvement candidates are stronger COM4/reporter fault observability and recovery (the original interruption remains unexplained), and expanded data and evaluation across mounting orientations (the frozen tree depends on two board-axis acceleration features). Do not present either as validated until implemented and measured.
