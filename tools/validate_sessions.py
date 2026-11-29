"""Validate independent recorded sessions and report non-overlapping 2 s windows."""
import argparse
import csv
import json
import hashlib
import math
import sys
from pathlib import Path
from capture_session import FIELDS, FIELDS_V2, FIELDS_V3, LABELS

WINDOW_SAMPLES = 100

def inspect_session(path):
    errors = []
    try:
        meta = json.loads((path / 'metadata.json').read_text(encoding='utf-8-sig'))
        with (path / 'samples.csv').open(newline='', encoding='utf-8-sig') as f:
            reader = csv.DictReader(f)
            header = tuple(reader.fieldnames or ())
            if header not in (FIELDS, FIELDS_V2, FIELDS_V3):
                raise ValueError('unexpected CSV header')
            rows = list(reader)
    except (OSError, ValueError, json.JSONDecodeError) as exc:
        return None, 0, [f'{path}: {exc}']
    required = ('session_id', 'trial_id', 'started_utc', 'ended_utc')
    if not all(meta.get(k) for k in required): errors.append('missing session metadata')
    schema = meta.get('schema')
    if schema not in (1, 2, 3) or meta.get('label') not in LABELS or meta.get('split') not in ('train', 'test'):
        errors.append('invalid schema, label or split')
    expected_headers = {1: FIELDS, 2: FIELDS_V2, 3: FIELDS_V3}
    ranges = {1: (250, 2), 2: (500, 2), 3: (1000, 4)}
    gyro_range, accel_range = ranges.get(schema, (0, 0))
    if header != expected_headers.get(schema): errors.append('schema and CSV header mismatch')
    if schema == 1: errors.append('legacy recording lacks freshness evidence; cannot accept for training')
    if schema in ranges and (meta.get('gyro_range_dps') != gyro_range or meta.get('accel_range_g') != accel_range):
        errors.append('invalid range metadata for schema')
    if meta.get('nominal_rate_hz') != 50 or meta.get('window_seconds') != 2:
        errors.append('unexpected rate or window size')
    if not meta.get('complete') or meta.get('rows') != len(rows): errors.append('incomplete capture or row count mismatch')
    if len(rows) < WINDOW_SAMPLES: errors.append('fewer than 100 samples')
    previous = None
    intervals, reads, lates = [], [], []
    for index, row in enumerate(rows, 2):
        try:
            ints = [int(row[k]) for k in FIELDS[:8]]
            vals = [float(row[k]) for k in FIELDS[8:]]
            seq, t, read, late, missed, dropped, status, who = ints
            if header in (FIELDS_V2, FIELDS_V3):
                config = tuple(int(row[k]) for k in FIELDS_V2[14:20])
                uart_errors = int(row['uart_errors'])
                expected_config = (schema, gyro_range, 100, 4, 4, 9)
                if config != expected_config or (header == FIELDS_V3 and int(row['accel_range_g']) != accel_range):
                    raise ValueError('invalid firmware configuration')
                if uart_errors < 0: raise ValueError('invalid UART counter')
            reads.append(read); lates.append(late)
            prior = previous
            if prior: intervals.append(t - prior[1])
            previous = (seq, t, missed, dropped, uart_errors if header in (FIELDS_V2, FIELDS_V3) else 0)
            if any(not math.isfinite(v) for v in vals) or any(abs(v) > accel_range * 1.01 for v in vals[:3]) or any(abs(v) > gyro_range * 1.01 for v in vals[3:]):
                raise ValueError('nonfinite or out-of-range sensor value')
            if any(abs(v) >= gyro_range * 0.98 for v in vals[3:]): raise ValueError('gyro saturation or near saturation')
            if any(abs(v) >= accel_range * 0.98 for v in vals[:3]): raise ValueError('accelerometer saturation or near saturation')
            if min(seq, t, read, late, missed, dropped) < 0: raise ValueError('negative counter or timing value')
            if status != 0 or who not in (0xAF, 0xAE): raise ValueError('sensor status or identity invalid')
            if read >= 20 or late > 2: raise ValueError('read exceeded period or lateness exceeded 2 ms')
            if prior:
                ps, pt, pm, pd, pu = prior
                if seq != ps + 1 or not 18 <= t - pt <= 22: raise ValueError('missing sample or interval outside 18–22 ms')
                if missed != pm or dropped != pd: raise ValueError('missed or dropped sample counter changed')
                if header in (FIELDS_V2, FIELDS_V3) and uart_errors != pu: raise ValueError('UART error counter changed')
        except (ValueError, TypeError, KeyError) as exc:
            errors.append(f'row {index}: {exc}')
            if len(errors) >= 20: errors.append('further errors omitted'); break
    fingerprints = []
    for i in range(0, len(rows) - WINDOW_SAMPLES + 1, WINDOW_SAMPLES):
        encoded = '\n'.join(','.join(row.get(k, '') for k in FIELDS[8:]) for row in rows[i:i+WINDOW_SAMPLES]).encode()
        fingerprints.append(hashlib.sha256(encoded).hexdigest())
    meta['_window_hashes'] = fingerprints
    review_path = path / 'window_review.json'
    if review_path.exists():
        try:
            review = json.loads(review_path.read_text(encoding='utf-8'))
            accepted = review.get('accepted_windows')
            if review.get('reviewed') is not True or review.get('total_windows') != len(fingerprints) or not isinstance(accepted, list) or any(type(i) is not int or i < 1 or i > len(fingerprints) for i in accepted) or len(set(accepted)) != len(accepted):
                raise ValueError('invalid window review')
            meta['_accepted_windows'] = accepted
        except (OSError, ValueError, AttributeError) as exc:
            errors.append(f'invalid window review: {exc}')
    if intervals and reads and lates:
        mean = sum(intervals) / len(intervals)
        meta['_timing'] = {'interval_min_ms': min(intervals), 'interval_max_ms': max(intervals), 'interval_mean_ms': mean, 'rate_hz': 1000 / mean if mean > 0 else 0, 'max_jitter_ms': max(abs(d - 20) for d in intervals), 'read_max_ms': max(reads), 'late_max_ms': max(lates)}
    return meta, len(rows) // WINDOW_SAMPLES, errors

def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('sessions', nargs='+', type=Path)
    p.add_argument('--require-minimums', action='store_true', help='require 30 train and 10 test windows per class')
    args = p.parse_args(); totals = {(label, split): 0 for label in LABELS for split in ('train', 'test')}
    trials = {}; ids = set(); seen_windows = {}; failed = False
    for path in args.sessions:
        meta, windows, errors = inspect_session(path)
        if meta:
            key = (meta.get('label'), meta.get('split'))
            sid, trial = meta.get('session_id'), meta.get('trial_id')
            benchmark = meta.get('purpose') == 'benchmark' or (isinstance(trial, str) and 'benchmark' in trial.lower())
            accepted = meta.get('_accepted_windows')
            if not benchmark and accepted is None:
                errors.append('window label review required before dataset acceptance')
            if sid in ids: errors.append('duplicate session ID')
            ids.add(sid)
            if trial in trials: errors.append('duplicate trial ID (trials must be independent)')
            trials[trial] = key
            hashes = meta.get('_window_hashes', [])
            selected_hashes = [hashes[i-1] for i in (accepted or [])]
            if not errors:
                for digest in selected_hashes:
                    if digest in seen_windows and seen_windows[digest] != sid:
                        errors.append('duplicate window found in another session')
                        break
            if not errors:
                for digest in selected_hashes: seen_windows[digest] = sid
            if not errors and key in totals and not benchmark: totals[key] += len(accepted)
        print(f'{path}: {windows} complete non-overlapping windows; ' + ('PASS' if not errors else 'FAIL'))
        if meta and not benchmark and accepted is not None: print(f'  label review: {len(accepted)} accepted, {windows - len(accepted)} excluded')
        if meta and benchmark: print('  benchmark: excluded from dataset minimum counts')
        if meta and meta.get('_timing'): print('  timing:', meta['_timing'])
        for error in errors: print('  ' + error)
        failed |= bool(errors)
    for (label, split), count in totals.items():
        print(f'{label} {split}: {count} valid windows')
        if args.require_minimums and count < (30 if split == 'train' else 10): failed = True
    return 1 if failed else 0

if __name__ == '__main__':
    sys.exit(main())
