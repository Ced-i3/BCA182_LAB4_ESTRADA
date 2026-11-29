import csv
import json
import tempfile
import unittest
from pathlib import Path
import sys
import subprocess
import shutil
sys.path.insert(0, str(Path(__file__).resolve().parents[1] / 'tools'))
from capture_session import FIELDS, FIELDS_V2, FIELDS_V3, check_current_config, parse_line
from validate_sessions import inspect_session

class FirmwareScalingTests(unittest.TestCase):
    def test_firmware_fixed_point_expressions_compile(self):
        root = Path(__file__).resolve().parents[1]
        compiler = shutil.which('arm-none-eabi-gcc')
        if not compiler:
            candidate = Path.home() / '.platformio/packages/toolchain-gccarmnoneeabi/bin/arm-none-eabi-gcc.exe'
            if candidate.exists(): compiler = str(candidate)
        if not compiler:
            self.skipTest('ARM GCC toolchain unavailable')
        with tempfile.TemporaryDirectory() as tmp:
            result = subprocess.run([compiler, '-std=c11', '-I', str(root / 'include'), '-c',
                                     str(root / 'tests/test_imu_scaling.c'), '-o', str(Path(tmp) / 'scaling.o')],
                                    capture_output=True, text=True)
            self.assertEqual(result.returncode, 0, result.stderr)

# Invented values here test software only; they are never training data.
class ValidationTests(unittest.TestCase):
    def make_session(self, root):
        path = Path(root)
        meta = dict(schema=3, gyro_range_dps=1000, accel_range_g=4, session_id='session', trial_id='trial', started_utc='2026-01-01T00:00:00Z', ended_utc='2026-01-01T00:00:02Z', label='STATIONARY', split='train', nominal_rate_hz=50, window_seconds=2, complete=True, rows=100)
        (path / 'metadata.json').write_text(json.dumps(meta))
        (path / 'window_review.json').write_text(json.dumps(dict(reviewed=True, total_windows=1, accepted_windows=[1])))
        rows = [[i, i*20, 5, 0, 0, 0, 0, 175, 0.0, 0.0, 1.0, 0.0, 0.0, 0.0, 3, 1000, 100, 4, 4, 9, 0, 4] for i in range(100)]
        self.write_rows(path, rows)
        return path, rows
    def write_rows(self, path, rows, fields=FIELDS_V3):
        with (path / 'samples.csv').open('w', newline='') as f:
            w=csv.writer(f); w.writerow(fields); w.writerows(rows)
    def test_valid_fixture(self):
        with tempfile.TemporaryDirectory() as tmp:
            p, _ = self.make_session(tmp); _, windows, errors = inspect_session(p)
            self.assertEqual(windows, 1); self.assertEqual(errors, [])
    def test_missing_and_invalid(self):
        with tempfile.TemporaryDirectory() as tmp:
            p, rows = self.make_session(tmp); rows[20][0] += 1; rows[50][8] = float('nan'); self.write_rows(p, rows)
            _, _, errors = inspect_session(p); self.assertTrue(any('missing sample' in x for x in errors)); self.assertTrue(any('nonfinite' in x for x in errors))
    def test_drops_and_timing(self):
        with tempfile.TemporaryDirectory() as tmp:
            p, rows = self.make_session(tmp); rows[10][5] = 1; rows[11][3] = 3; self.write_rows(p, rows)
            _, _, errors = inspect_session(p); self.assertTrue(any('counter changed' in x for x in errors)); self.assertTrue(any('lateness' in x for x in errors))
    def test_invalid_label_and_duplicate_sessions(self):
        with tempfile.TemporaryDirectory() as tmp:
            one = Path(tmp) / 'one'; two = Path(tmp) / 'two'; one.mkdir(); two.mkdir()
            self.make_session(one); self.make_session(two)
            m = json.loads((two / 'metadata.json').read_text()); m.update(session_id='other', trial_id='other', split='test')
            (two / 'metadata.json').write_text(json.dumps(m))
            result = subprocess.run([sys.executable, str(Path(__file__).resolve().parents[1] / 'tools' / 'validate_sessions.py'), str(one), str(two)], capture_output=True, text=True)
            self.assertNotEqual(result.returncode, 0); self.assertIn('duplicate window', result.stdout)
            m['label'] = 'WRONG'; (two / 'metadata.json').write_text(json.dumps(m))
            _, _, errors = inspect_session(two); self.assertTrue(any('label' in e for e in errors))
    def test_wire_parser(self):
        self.assertEqual(parse_line('S,1,20,5,0,0,0,0,175,1000,0,-1000,2500,0,-2500')[8:], [1,0,-1,2.5,0,-2.5])
        with self.assertRaises(ValueError): parse_line('not a sample')
        row = parse_line('S,1,20,5,0,0,0,0,175,1000,0,-1000,2500,0,-2500,3,1000,100,4,4,9,0,4')
        check_current_config(row)
        self.assertEqual(row[8:14], [1, 0, -1, 2.5, 0, -2.5])
        row[-1] = 2
        with self.assertRaises(ValueError): check_current_config(row)
    def test_saturation_freshness_and_configuration(self):
        for column, value, expected in [(11, 980, 'saturation'), (8, 3.92, 'saturation'), (6, 7, 'status'), (15, 500, 'configuration'), (21, 2, 'configuration'), (20, 1, 'UART error')]:
            with self.subTest(column=column), tempfile.TemporaryDirectory() as tmp:
                p, rows = self.make_session(tmp); rows[10][column] = value; self.write_rows(p, rows)
                _, _, errors = inspect_session(p)
                self.assertTrue(any(expected in e for e in errors), errors)
    def test_initial_counter_baseline(self):
        with tempfile.TemporaryDirectory() as tmp:
            p, rows = self.make_session(tmp)
            for row in rows: row[4] = 4
            self.write_rows(p, rows)
            _, _, errors = inspect_session(p)
            self.assertEqual(errors, [])
    def test_metadata_range_mismatch(self):
        with tempfile.TemporaryDirectory() as tmp:
            p, _ = self.make_session(tmp)
            m = json.loads((p / 'metadata.json').read_text()); m['accel_range_g'] = 2
            (p / 'metadata.json').write_text(json.dumps(m))
            _, _, errors = inspect_session(p)
            self.assertTrue(any('range metadata' in e for e in errors))
    def test_benchmarks_excluded_from_dataset_totals(self):
        for marker in ('purpose', 'trial'):
            with self.subTest(marker=marker), tempfile.TemporaryDirectory() as tmp:
                p, _ = self.make_session(tmp)
                m = json.loads((p / 'metadata.json').read_text())
                if marker == 'purpose': m['purpose'] = 'benchmark'
                else: m['trial_id'] = 'phase3a_benchmark_stationary'
                (p / 'metadata.json').write_text(json.dumps(m))
                result = subprocess.run([sys.executable, str(Path(__file__).resolve().parents[1] / 'tools' / 'validate_sessions.py'), '--require-minimums', str(p)], capture_output=True, text=True)
                self.assertNotEqual(result.returncode, 0)
                self.assertIn('benchmark: excluded', result.stdout)
                self.assertIn('STATIONARY train: 0 valid windows', result.stdout)
    def test_missing_or_excluded_review_never_counts(self):
        with tempfile.TemporaryDirectory() as tmp:
            p, _ = self.make_session(tmp)
            review = p / 'window_review.json'; review.unlink()
            validator = str(Path(__file__).resolve().parents[1] / 'tools' / 'validate_sessions.py')
            result = subprocess.run([sys.executable, validator, str(p)], capture_output=True, text=True)
            self.assertNotEqual(result.returncode, 0); self.assertIn('label review required', result.stdout)
            review.write_text(json.dumps(dict(reviewed=True, total_windows=1, accepted_windows=[])))
            result = subprocess.run([sys.executable, validator, str(p)], capture_output=True, text=True)
            self.assertEqual(result.returncode, 0); self.assertIn('0 accepted, 1 excluded', result.stdout)
            self.assertIn('STATIONARY train: 0 valid windows', result.stdout)
    def test_invalid_session_does_not_poison_duplicate_checks(self):
        with tempfile.TemporaryDirectory() as tmp:
            one = Path(tmp) / 'invalid'; two = Path(tmp) / 'valid'; one.mkdir(); two.mkdir()
            self.make_session(one); self.make_session(two)
            meta = json.loads((one / 'metadata.json').read_text()); meta['complete'] = False
            (one / 'metadata.json').write_text(json.dumps(meta))
            meta = json.loads((two / 'metadata.json').read_text()); meta.update(session_id='other', trial_id='other')
            (two / 'metadata.json').write_text(json.dumps(meta))
            validator = str(Path(__file__).resolve().parents[1] / 'tools' / 'validate_sessions.py')
            result = subprocess.run([sys.executable, validator, str(one), str(two)], capture_output=True, text=True)
            self.assertNotEqual(result.returncode, 0)
            self.assertIn(f'{two}: 1 complete non-overlapping windows; PASS', result.stdout)
            self.assertIn('STATIONARY train: 1 valid windows', result.stdout)
    def test_review_cli_preserves_existing_review(self):
        with tempfile.TemporaryDirectory() as tmp:
            p, _ = self.make_session(tmp)
            review = p / 'window_review.json'; original = review.read_text()
            script = str(Path(__file__).resolve().parents[1] / 'tools' / 'review_session.py')
            result = subprocess.run([sys.executable, script, str(p), '--accept', 'none'], capture_output=True, text=True)
            self.assertNotEqual(result.returncode, 0); self.assertEqual(review.read_text(), original)
            review.unlink()
            result = subprocess.run([sys.executable, script, str(p), '--accept', 'none'], capture_output=True, text=True)
            self.assertEqual(result.returncode, 0, result.stderr)
            self.assertEqual(json.loads(review.read_text())['accepted_windows'], [])
    def test_legacy_ranges_and_freshness(self):
        with tempfile.TemporaryDirectory() as tmp:
            p, rows = self.make_session(tmp)
            m = json.loads((p / 'metadata.json').read_text())
            m.update(schema=2, gyro_range_dps=500, accel_range_g=2)
            (p / 'metadata.json').write_text(json.dumps(m))
            for row in rows: row[14:16] = [2, 500]; row.pop()
            self.write_rows(p, rows, FIELDS_V2)
            _, _, errors = inspect_session(p); self.assertEqual(errors, [])
            rows[10][11] = 490; self.write_rows(p, rows, FIELDS_V2)
            _, _, errors = inspect_session(p); self.assertTrue(any('gyro saturation' in e for e in errors))
            m.update(schema=1, gyro_range_dps=250); (p / 'metadata.json').write_text(json.dumps(m))
            self.write_rows(p, [row[:14] for row in rows], FIELDS)
            _, _, errors = inspect_session(p); self.assertTrue(any('lacks freshness' in e for e in errors))
if __name__ == '__main__': unittest.main()
