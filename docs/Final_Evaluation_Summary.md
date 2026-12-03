# SmartGuard evaluation summary

## Instructor-witnessed product testing

The project owner reports that the instructor personally witnessed **60 completed independent physical trials**. The reported outcomes are:

| Expected condition | Trials | Operator-reported result |
| --- | ---: | --- |
| STATIONARY | 20 | Successful |
| MINOR_DISTURBANCE | 20 | Successful |
| SIGNIFICANT_MOVEMENT | 20 | Successful |
| **Total** | **60** | **Completed** |

According to the owner, stationary conditions were identified correctly; gentle disturbances did not activate the alarm; significant movement activated the alarm; arming, disarming, acknowledgement and diagnostics operated; and the LCD, matrix and buzzer supplied the expected feedback. These results are presented as the owner's account of physical testing and instructor observation. Individual trial timestamps, raw per-trial logs and a telemetry-derived 60-trial confusion matrix are not available. The private Phase 7 log contains individually annotated records for two stationary trials and an unconfirmed third; it does not independently reconstruct the owner's full 60-trial account.

An earlier observation showed white/yellow matrix pixels illuminated while the display said DISARMED. That historical observation remains unresolved; the operator's later overall success report does not identify its cause or establish that every disarmed transition cleared every pixel. The exact physical direction of the amber animation is also unverified in the available record.

## Recorded embedded inference

An independently recorded serial observation lasted approximately **15 minutes 36 seconds** and contained **469 consecutive valid paired inference records**. Median inference computation was **1.633 ms**, p95 **1.634 ms**; last-sample-to-result median/p95 were **6/6 ms** and last-sample-to-UART-completion median/p95 were **13/13 ms**. Invalid windows, missed slots, queue drops, UART errors and reported sensor/output errors were zero during that interval; minimum reported free heap was **1,560 bytes**. The timing uses the configured 168 MHz clock and 1 ms tick resolution. The approximately two-second acquisition window and physical actuator response are additional. The log demonstrates telemetry continuity, not continuous observation of physical control responsiveness.

The 469-record snapshot corresponds to sequence numbers 14–482. The logger continued briefly after that snapshot: the preserved full log contains 489 valid paired records. Reanalysis of the original 469-record segment reproduces the timing values above.

## Held-out ML evaluation

The archived decision-tree evaluation reported **92.86% accuracy**, compared with **76.79%** for the threshold baseline. This is the earlier held-out window evaluation, not the 60 product trials above. Its saved metrics predate the portable comparator correction and have not been recomputed; threshold-boundary differences are possible. The test set is small, sessions are correlated, and stationary train/test sessions were collected close together. See [Phase 4 report](Phase4_Training_Report.md).

## Remaining evidence and limitations

The firmware runs inference locally, but the recorded evidence does not establish an uninterrupted five-minute demonstration with internet disconnected, a controlled sensor fault test, or continuous physical control responsiveness for the full 15-minute serial observation. Matrix OFF behavior and amber rotation direction need further physical verification. Bounded I²C recovery exists, but a successful recovery from a physically stuck bus has not been established. The two-axis model depends on mounting and conditions; wider deployment and product-level security reliability are not demonstrated.
