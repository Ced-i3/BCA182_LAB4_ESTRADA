"""Capture one private, explicitly labelled recording from collection firmware."""
import argparse
import csv
import json
import re
import sys
import uuid
from datetime import datetime, timezone
from pathlib import Path

LABELS = ("STATIONARY", "MINOR_DISTURBANCE", "SIGNIFICANT_MOVEMENT")
FIELDS = ("seq", "t_ms", "read_ms", "late_ms", "missed_total", "dropped_total", "status", "who", "ax_g", "ay_g", "az_g", "gx_dps", "gy_dps", "gz_dps")
FIELDS_V2 = FIELDS + ("schema", "gyro_range_dps", "imu_rate_hz", "gyro_dlpf", "accel_dlpf", "sample_div", "uart_errors")
FIELDS_V3 = FIELDS_V2 + ("accel_range_g",)

def parse_line(line):
    parts = line.strip().split(',')
    if len(parts) not in (15, 22, 23) or parts[0] != 'S':
        raise ValueError('not a collection sample')
    values = [int(v) for v in parts[1:]]
    return values[:8] + [v / 1000 for v in values[8:14]] + values[14:]

def check_current_config(row):
    if len(row) != len(FIELDS_V3) or tuple(row[14:20]) != (3, 1000, 100, 4, 4, 9) or row[21] != 4:
        raise ValueError('firmware schema or configuration mismatch: expected collection schema 3')

def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--port', default='COM4')
    parser.add_argument('--label', required=True, choices=LABELS)
    parser.add_argument('--split', required=True, choices=('train', 'test'))
    parser.add_argument('--trial', required=True, help='Anonymous unique trial identifier; no personal information')
    parser.add_argument('--seconds', required=True, type=int)
    args = parser.parse_args()
    if not re.fullmatch(r'[A-Za-z0-9_-]{1,32}', args.trial) or args.seconds < 2:
        parser.error('trial must be 1–32 letters/digits/_/- and seconds must be >= 2')
    try:
        import serial
    except ImportError:
        parser.error('install pyserial: python -m pip install pyserial')
    import time
    session_id = uuid.uuid4().hex
    path = Path('data/sessions') / session_id
    path.mkdir(parents=True, exist_ok=False)
    metadata = {'schema': 3, 'session_id': session_id, 'label': args.label, 'split': args.split,
                'trial_id': args.trial, 'started_utc': datetime.now(timezone.utc).isoformat(),
                'nominal_rate_hz': 50, 'window_seconds': 2, 'duration_requested_s': args.seconds,
                'firmware_mode': 'collection', 'imu': 'ICM20608 at 0x68; WHO_AM_I in each record',
                'accel_range_g': 4, 'gyro_range_dps': 1000, 'ap3216c': 'not sampled',
                'port': args.port, 'baud': 115200, 'complete': False, 'rows': 0}
    meta_file = path / 'metadata.json'
    def save():
        meta_file.write_text(json.dumps(metadata, indent=2) + '\n', encoding='utf-8')
    save()
    try:
        with serial.Serial(args.port, 115200, timeout=1) as port, (path / 'samples.csv').open('x', newline='', encoding='utf-8') as f:
            port.reset_input_buffer()
            port.readline()  # discard a possibly truncated first serial line
            writer = csv.writer(f); writer.writerow(FIELDS_V3)
            deadline = time.monotonic() + args.seconds
            print(f'Recording {args.label} to {path}; begin now.', flush=True)
            while time.monotonic() < deadline:
                raw = port.readline()
                if not raw:
                    continue
                line = raw.decode('ascii', errors='strict').strip()
                if line.startswith('#SMARTGUARD,'):
                    continue
                row = parse_line(line)
                check_current_config(row)
                writer.writerow(row); metadata['rows'] += 1
        if not metadata['rows']:
            raise RuntimeError('no collection samples received; check port and firmware mode')
        metadata['complete'] = True
    except (OSError, UnicodeError, ValueError, RuntimeError, serial.SerialException, KeyboardInterrupt) as exc:
        metadata['error'] = type(exc).__name__ + ': ' + str(exc)
        print(f'Capture incomplete: {metadata["error"]}', file=sys.stderr)
        return 1
    finally:
        metadata['ended_utc'] = datetime.now(timezone.utc).isoformat(); save()
    print(f'Captured {metadata["rows"]} rows. Validate before use.')
    return 0

if __name__ == '__main__':
    sys.exit(main())
