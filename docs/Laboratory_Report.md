# BCA182 Laboratory Activity 4 — SmartGuard laboratory report

## Problem and system design

SmartGuard is a prototype intended to warn a user when a personal item such as a lunchbox is moved. An RT-Spark STM32F407ZGT6 acquires ICM20608 accelerometer and gyroscope readings at nominal 50 Hz. A 100-sample, two-second non-overlapping window feeds a trained decision tree locally on the microcontroller. The three classes are STATIONARY, MINOR_DISTURBANCE and SIGNIFICANT_MOVEMENT. AP3216C light and proximity readings provide diagnostics rather than model inputs.

FreeRTOS separates acquisition, inference, control, display, diagnostics and serial reporting. UP arms; DOWN disarms; RIGHT acknowledges the latched alarm; LEFT toggles diagnostics. The LCD displays state and classification. The normal product source selects dim green for armed stationary, amber animation for minor disturbance, and red/white matrix lighting with a buzzer for an alarm. Invalid or missing predictions produce a fault rather than a new valid classification. The system is an experimental prototype and is not a certified security device.

The IMU acquisition task runs at priority 3, with 512 stack words. Inference runs at priority 2 with 768 words; security control runs at priority 2 with 384 words. UART reporting, LCD and optical diagnostics run at priority 1 with 512, 384 and 384 words respectively. A 64-record sample queue connects acquisition to inference, and bounded queues carry results to reporting and control. The reported product build used 25,888 bytes of Flash and 18,420 bytes in the PlatformIO main-RAM report; runtime heap and stack margins are reported below. These figures are whole-firmware build estimates, not a separately measured model footprint.

## Data and model

The reviewed private dataset contained 48/24 stationary, 40/16 minor-disturbance and 40/16 significant-movement train/test windows. Splits were assigned by session, without overlapping windows. The frozen depth-two tree uses Z-axis acceleration range and X-axis population standard deviation. The archived held-out evaluation reported **92.86% accuracy**, versus **76.79%** for a threshold baseline. These held-out windows are distinct from the physical product tests below. The [training report](Phase4_Training_Report.md) records the confusion matrices, small sample limitations and later comparator correction.

## Physical product testing

The project owner reports that **60 independent physical trials were completed and personally witnessed by the instructor**: 20 stationary, 20 minor disturbance and 20 significant movement. The owner reports successful outcomes in each class. Stationary tests checked that the item was recognized as stationary; minor tests used taps or vibration and checked that no alarm was activated; significant tests used meaningful item handling and checked that the security alarm activated. The owner also reports successful arming, disarming, acknowledgement and diagnostics, with LCD, RGB matrix and buzzer feedback.

These results represent operator-confirmed physical observations and the owner's report of instructor witnessing. Individual timestamps and a complete per-trial telemetry record are not available, so this report does not present a reconstructed 60-trial confusion matrix or calculated trial-level accuracy. An earlier observation of white/yellow pixels in DISARMED mode remains an unresolved matrix limitation.

## Embedded performance

An independent serial observation captured 469 consecutive valid paired inference records over approximately 15 minutes 36 seconds. Median/p95 inference computation was 1.633/1.634 ms. Median and p95 last-sample-to-result were 6 ms, and last-sample-to-UART-completion were 13 ms. The reported invalid-window, missed-slot, queue-drop, UART and sensor/output error counters stayed at zero; minimum reported free heap was 1,560 bytes. These values use the nominal configured clock and 1 ms timestamp resolution. They exclude the window acquisition time and do not measure physical alarm response. The log alone does not establish continuous physical observation of buttons or outputs.

The reported minimum stack high-water marks were 424 words for acquisition, 569 for inference, 277 for UART reporting, 321 for security control, 333 for LCD and 321 for optical diagnostics. The last recorded product upload was based on commit `ebf9f89` plus an uncommitted source diff; OpenOCD reported verification success at upload. The subsequently committed source snapshot is `8e8a1c4`; the board was not independently read back during preparation of this report.

## Limitations and improvements

The model relies on two board-axis acceleration features and may change behavior with mounting orientation, item or environment. The dataset and held-out sessions are limited. The DISARMED matrix-clearing observation and physical direction of the amber animation need follow-up. The original COM4 interruption remains unexplained. The available evidence does not establish a five-minute disconnected-internet demonstration or controlled sensor fault injection.

Two evidence-based future improvements are stronger serial/output fault observability and recovery, and collection and evaluation across more orientations, users and objects. Further testing should measure actual LED waveform and physical alert latency. See the [evaluation summary](Final_Evaluation_Summary.md), [Phase 5 evidence](Phase5_Inference.md) and [Phase 6 notes](Phase6_Work_In_Progress.md).
