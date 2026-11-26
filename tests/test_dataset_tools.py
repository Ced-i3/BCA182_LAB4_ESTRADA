import csv
import json
import tempfile
import unittest
from pathlib import Path
import sys
import subprocess
sys.path.insert(0, str(Path(__file__).resolve().parents[1] / 'tools'))
from capture_session import FIELDS, FIELDS_V2, parse_line
from validate_sessions import inspect_session

# Invented values here test software only; they are never training data.
class ValidationTests(unittest.TestCase):
    def make_session(self, root):
        path = Path(root)
        meta = dict(schema=2, gyro_range_dps=500, session_id='session', trial_id='trial', started_utc='2026-01-01T00:00:00Z', ended_utc='2026-01-01T00:00:02Z', label='STATIONARY', split='train', nominal_rate_hz=50, window_seconds=2, complete=True, rows=100)
        (path / 'metadata.json').write_text(json.dumps(meta))
        rows = [[i, i*20, 5, 0, 0, 0, 0, 175, 0.0, 0.0, 1.0, 0.0, 0.0, 0.0, 2, 500, 100, 4, 4, 9, 0] for i in range(100)]
        self.write_rows(path, rows)
        return path, rows
    def write_rows(self, path, rows):
        with (path / 'samples.csv').open('w', newline='') as f:
            w=csv.writer(f); w.writerow(FIELDS_V2); w.writerows(rows)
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
    def test_saturation_freshness_and_configuration(self):
        for column, value, expected in [(11, 490, 'saturation'), (8, 1.96, 'saturation'), (6, 7, 'status'), (15, 250, 'configuration'), (20, 1, 'UART error')]:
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
if __name__ == '__main__': unittest.main()
