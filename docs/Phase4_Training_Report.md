# Phase 4: training and held-out evaluation

## Dataset and protocol

The aggregate reviewed-window validator passed before training. Only accepted schema 3 windows from valid, non-benchmark sessions were loaded; splits assigned during collection were preserved. The incorrectly labelled minor-disturbance test trial and another uncertain trial contributed zero windows. The anonymized [dataset manifest](../models/dataset_manifest.json) records per-session counts without private sensor samples or identifiers.

| Class | Train windows / contributing sessions | Test windows / contributing sessions |
| --- | ---: | ---: |
| STATIONARY | 48 / 4 | 24 / 2 |
| MINOR_DISTURBANCE | 40 / 4 | 16 / 2 |
| SIGNIFICANT_MOVEMENT | 40 / 4 | 16 / 2 |

Features were specified in advance in [ML Feature Specification](ML_Feature_Specification.md). All candidate tree models used these same features. Four-fold stratified session-grouped cross-validation used only the training sessions; each fold was checked for disjoint sessions and all classes. With seed 42, the search covered max depths 2, 3 and 4 and minimum leaf sizes 2, 4 and 8. Highest mean validation macro F1 won; ties favored smaller configured depth and larger leaf size. The selected configuration was max depth 2, minimum leaf 8, with fold macro F1 1.0000, 0.9696, 1.0000 and 1.0000 (mean 0.9924). This is a selection score, not an unbiased generalization estimate.

The baseline uses two thresholds on mean gyro magnitude: below the lower threshold = stationary; below the upper threshold = minor disturbance; otherwise significant movement. Candidate thresholds are training-partition quantiles; both thresholds maximize training macro F1, with ties retaining the first pair. In each validation fold they were independently fitted to that fold's training groups. Its fold macro F1 values were 1.0000, 1.0000, 0.9327 and 0.9666 (mean 0.9748). Final training-only thresholds were 1.814619 and 29.445796 degrees/s. The final tree and baseline were frozen before one held-out evaluation.

## Held-out results

**Phase 5 comparator note:** The original Python portable evaluator used a NumPy float32 comparison that can round a stored double threshold to float32. The helper was later corrected to promote the feature before comparison, matching the documented tree semantics. The following archived held-out figures were produced by the original helper and have not been recomputed after that correction; differences are possible for inputs immediately adjacent to a threshold. No model thresholds or training data were changed.

Rows are true classes and columns predicted classes, in order STATIONARY, MINOR_DISTURBANCE, SIGNIFICANT_MOVEMENT. Counts are windows, not independent events.

| Model | Confusion matrix rows | Accuracy | Macro F1 |
| --- | --- | ---: | ---: |
| Decision tree | `[20, 4, 0]`, `[0, 16, 0]`, `[0, 0, 16]` | 92.86% | 0.9327 |
| Threshold baseline | `[11, 13, 0]`, `[0, 16, 0]`, `[0, 0, 16]` | 76.79% | 0.7799 |

| Class | Tree precision / recall / F1 | Baseline precision / recall / F1 | Test windows |
| --- | --- | --- | ---: |
| STATIONARY | 1.0000 / 0.8333 / 0.9091 | 1.0000 / 0.4583 / 0.6286 | 24 |
| MINOR_DISTURBANCE | 0.8000 / 1.0000 / 0.8889 | 0.5517 / 1.0000 / 0.7111 | 16 |
| SIGNIFICANT_MOVEMENT | 1.0000 / 1.0000 / 1.0000 | 1.0000 / 1.0000 / 1.0000 | 16 |

The tree marked four stationary windows as minor disturbance; the baseline marked thirteen. Neither predicted significant movement for stationary or minor windows, and neither missed a significant-movement window in this test set. The two movement classes were separated in these 32 windows. The tree outperformed this one simple baseline on this split; this does not establish superiority to all possible rules or future performance.

The frozen tree has depth 2, 5 nodes and 3 leaves, using `az_g_range` and `ax_g_std`. The portable JSON representation has been checked against scikit-learn on training windows. An illustrative packed C table with four 8-bit node fields and one float threshold would use about 40 bytes for 5 nodes, assuming 8-byte nodes; compiler layout, code size, feature buffers, stack and complete firmware memory have not been measured. No STM32 inference or latency test has been performed.

## Reproducibility and limitations

The model is [smartguard_tree.json](../models/smartguard_tree.json), and the single test evaluation is [heldout_evaluation.json](../models/heldout_evaluation.json). The latter records the model SHA-256. The training artifact was generated twice from the same reviewed dataset and environment and was byte-identical. Python 3.13.15, NumPy 2.5.3 and scikit-learn 1.9.1 were used; exact dependencies are in `tools/requirements-ml.txt`.

```powershell
python -m pip install -r tools/requirements-ml.txt
python -B tools/train_model.py --output models/smartguard_tree.json
python -B tools/evaluate_model.py --model models/smartguard_tree.json --output models/heldout_evaluation.json
python -B tools/write_manifest.py --model models/smartguard_tree.json --evaluation models/heldout_evaluation.json --output models/dataset_manifest.json
```

The commands refuse to overwrite existing outputs; use new paths to reproduce. A repeated evaluation is a reproducibility check, not a new independent test. Raw sensor data and window reviews are private and required to reproduce locally. Labels reflect the operator's review, not an independent observer. There are only two held-out sessions per class; windows within a session are correlated. Stationary train and test sessions were collected close together on the same day. IDs and exact-duplicate checks cannot prove independence or detect all near duplicates. Different people, items, mounts, orientations and environments remain untested. There is no claim of generalization or product-ready alarm reliability.

The tree is a compact candidate for Phase 5 experimentation, not yet a deployable validated alarm model. Phase 5 must implement matching C feature extraction and tree arithmetic, compare MCU results with this reference—including boundary cases—and measure full firmware memory, latency and real hardware behavior before integration.
