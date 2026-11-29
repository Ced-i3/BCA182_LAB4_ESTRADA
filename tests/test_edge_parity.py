"""Host-compiled C versus the frozen Python model; no held-out samples are used."""
import csv
import ctypes
import hashlib
import json
import os
import shutil
import subprocess
import sys
import tempfile
import unittest
from pathlib import Path
import numpy as np

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / 'tools'))
from ml_features import AXES, extract_features
from train_model import discover, portable_predict
from validate_sessions import inspect_session

class EdgeWindow(ctypes.Structure):
    _fields_ = [('ax', ctypes.c_int16 * 100), ('az', ctypes.c_int16 * 100), ('count', ctypes.c_uint16)]

class EdgeParityTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        zig = os.environ.get('SMARTGUARD_ZIG') or shutil.which('zig')
        local = ROOT / '.pio/hostcc/ziglang/zig.exe'
        if not zig and local.exists(): zig = str(local)
        if not zig: raise unittest.SkipTest('host Zig compiler unavailable; C parity not executed')
        cls.tmp = tempfile.TemporaryDirectory()
        dll = Path(cls.tmp.name) / ('edge.dll' if os.name == 'nt' else 'edge.so')
        command = [zig, 'cc', '-std=c11', '-O2', '-shared', '-I', str(ROOT/'include'), str(ROOT/'src/edge_model.c'), '-o', str(dll)]
        if os.name == 'nt': command.insert(-2, '-Wl,--export-all-symbols')
        else: command.append('-lm')
        result = subprocess.run(command, capture_output=True, text=True)
        if result.returncode: raise RuntimeError('C compiler failed: ' + result.stderr)
        cls.c = ctypes.CDLL(str(dll))
        cls.c.edge_features.argtypes = [ctypes.POINTER(ctypes.c_int16), ctypes.POINTER(ctypes.c_int16), ctypes.c_size_t, ctypes.POINTER(ctypes.c_float), ctypes.POINTER(ctypes.c_float)]
        cls.c.edge_features.restype = ctypes.c_int
        cls.c.edge_predict.argtypes = [ctypes.c_float, ctypes.c_float]; cls.c.edge_predict.restype = ctypes.c_int
        cls.c.edge_window_push.argtypes = [ctypes.POINTER(EdgeWindow), ctypes.c_int, ctypes.c_int16, ctypes.c_int16]; cls.c.edge_window_push.restype = ctypes.c_int
        cls.c.edge_window_reset.argtypes = [ctypes.POINTER(EdgeWindow)]
        cls.model = json.loads((ROOT/'models/smartguard_tree.json').read_text(encoding='utf-8'))
    @classmethod
    def tearDownClass(cls):
        if os.name == 'nt':
            import _ctypes
            _ctypes.FreeLibrary(cls.c._handle)
        del cls.c
        cls.tmp.cleanup()

    def python_tree(self, values):
        tree = self.model['tree']; node = 0
        while tree['left'][node] != -1:
            # Explicit Python float promotes float32 input to binary64, matching sklearn's threshold comparison.
            node = tree['left'][node] if float(values[tree['feature'][node]]) <= tree['threshold'][node] else tree['right'][node]
        return tree['class_index'][node]

    def test_training_windows(self):
        root = ROOT/'data/sessions'
        if not root.exists(): self.skipTest('private reviewed training sessions unavailable')
        counts = {}; max_range = max_std = 0.0; total = 0
        for path in discover(root):
            meta, _, errors = inspect_session(path)
            self.assertFalse(errors)
            if meta['split'] != 'train' or not meta['_accepted_windows']: continue
            with (path/'samples.csv').open(newline='', encoding='utf-8-sig') as f: rows = list(csv.DictReader(f))
            for number in meta['_accepted_windows']:
                window = rows[(number-1)*100:number*100]
                reference = np.asarray(extract_features([[row[k] for k in AXES] for row in window]), dtype=np.float32)
                ax = (ctypes.c_int16*100)(*[round(float(row['ax_g'])*1000) for row in window])
                az = (ctypes.c_int16*100)(*[round(float(row['az_g'])*1000) for row in window])
                cr, cs = ctypes.c_float(), ctypes.c_float()
                self.assertEqual(self.c.edge_features(ax, az, 100, ctypes.byref(cr), ctypes.byref(cs)), 1)
                max_range = max(max_range, abs(cr.value-float(reference[8])))
                max_std = max(max_std, abs(cs.value-float(reference[1])))
                expected = self.python_tree(reference)
                self.assertEqual(int(portable_predict(self.model['tree'], np.asarray([reference]))[0]), expected)
                self.assertEqual(self.c.edge_predict(cr.value, cs.value), expected)
                counts[meta['label']] = counts.get(meta['label'], 0)+1; total += 1
        self.assertEqual(counts, {'STATIONARY':48,'MINOR_DISTURBANCE':40,'SIGNIFICANT_MOVEMENT':40})
        print(f'\nC parity: {total} training windows; max float32 feature differences range={max_range:.9g}, std={max_std:.9g}; predictions all match')

    def test_frozen_model_identity(self):
        digest = hashlib.sha256((ROOT/'models/smartguard_tree.json').read_bytes()).hexdigest()
        self.assertEqual(digest, '9f1abb6a838f40d8c482ae50a29f6a8b971aafffaf9f5ffbe5c2b6affd35d7f4')
        self.assertEqual(self.model['classes'], ['STATIONARY', 'MINOR_DISTURBANCE', 'SIGNIFICANT_MOVEMENT'])
        self.assertEqual(self.model['tree']['feature'], [8, -2, 1, -2, -2])

    def test_thresholds_and_invalid(self):
        for threshold, index in [(self.model['tree']['threshold'][0],8),(self.model['tree']['threshold'][2],1)]:
            center = np.float32(threshold)
            for v in (np.nextafter(center, np.float32(-np.inf)), center, np.nextafter(center, np.float32(np.inf))):
                x=np.zeros(20,dtype=np.float32); x[8]=np.float32(.1); x[1]=np.float32(.01); x[index]=v
                expected=self.python_tree(x)
                self.assertEqual(int(portable_predict(self.model['tree'], np.asarray([x]))[0]),expected)
                self.assertEqual(self.c.edge_predict(float(x[8]),float(x[1])),expected)
        self.assertEqual(self.c.edge_predict(float('nan'),0),255)
        a=(ctypes.c_int16*100)(*([0]*100)); out=ctypes.c_float()
        self.assertEqual(self.c.edge_features(a,a,99,ctypes.byref(out),ctypes.byref(out)),0)
        self.assertEqual(self.c.edge_features(None,a,100,ctypes.byref(out),ctypes.byref(out)),0)
        a[0]=3920
        self.assertEqual(self.c.edge_features(a,a,100,ctypes.byref(out),ctypes.byref(out)),0)

    def test_invalid_window_and_reset(self):
        w=EdgeWindow()
        for _ in range(99): self.assertEqual(self.c.edge_window_push(ctypes.byref(w),1,1000,0),0)
        self.assertEqual(self.c.edge_window_push(ctypes.byref(w),0,0,0),-1)
        self.assertEqual(w.count,0)
        for _ in range(99): self.assertEqual(self.c.edge_window_push(ctypes.byref(w),1,-1000,0),0)
        self.assertEqual(self.c.edge_window_push(ctypes.byref(w),1,-1000,0),1)
        self.c.edge_window_reset(ctypes.byref(w)); self.assertEqual(w.count,0)
        self.assertEqual(self.c.edge_window_push(ctypes.byref(w),1,3920,0),-1)

if __name__ == '__main__': unittest.main()
