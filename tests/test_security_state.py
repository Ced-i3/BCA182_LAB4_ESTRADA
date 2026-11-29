"""Exercise the portable security policy independently of STM32 hardware."""
import ctypes
import os
from pathlib import Path
import shutil
import subprocess
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[1]


class Control(ctypes.Structure):
    _fields_ = [('state', ctypes.c_int), ('healthy', ctypes.c_uint8), ('diagnostics', ctypes.c_uint8)]


class SecurityTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        zig = os.environ.get('SMARTGUARD_ZIG') or shutil.which('zig')
        local = ROOT / '.pio/hostcc/ziglang/zig.exe'
        if not zig and local.exists():
            zig = str(local)
        if not zig:
            raise unittest.SkipTest('host Zig compiler unavailable')
        cls.tmp = tempfile.TemporaryDirectory()
        dll = Path(cls.tmp.name) / ('security.dll' if os.name == 'nt' else 'security.so')
        cmd = [zig, 'cc', '-std=c11', '-shared', '-I', str(ROOT / 'include'), str(ROOT / 'src/security_state.c'), '-o', str(dll)]
        if os.name == 'nt':
            cmd.insert(-2, '-Wl,--export-all-symbols')
        subprocess.run(cmd, check=True, capture_output=True)
        cls.c = ctypes.CDLL(str(dll))
        cls.c.security_init.argtypes = [ctypes.POINTER(Control)]
        cls.c.security_button.argtypes = [ctypes.POINTER(Control), ctypes.c_int]
        cls.c.security_prediction.argtypes = [ctypes.POINTER(Control), ctypes.c_uint8]
        cls.c.security_fault.argtypes = [ctypes.POINTER(Control)]

    @classmethod
    def tearDownClass(cls):
        if os.name == 'nt':
            import _ctypes
            _ctypes.FreeLibrary(cls.c._handle)
        del cls.c
        cls.tmp.cleanup()

    def setUp(self):
        self.s = Control()
        self.c.security_init(ctypes.byref(self.s))

    def button(self, button): self.c.security_button(ctypes.byref(self.s), button)
    def prediction(self, value): self.c.security_prediction(ctypes.byref(self.s), value)

    def test_arming_and_latched_alarm(self):
        self.button(0); self.assertEqual(self.s.state, 0)
        self.prediction(0); self.button(0); self.assertEqual(self.s.state, 1)
        self.prediction(1); self.assertEqual(self.s.state, 1)
        self.prediction(2); self.assertEqual(self.s.state, 2)
        self.prediction(0); self.assertEqual(self.s.state, 2)
        self.button(2); self.assertEqual(self.s.state, 0)

    def test_invalid_fault_and_acknowledgement(self):
        self.prediction(0); self.button(0); self.prediction(255)
        self.assertEqual(self.s.state, 3)
        self.prediction(0); self.assertEqual(self.s.state, 3)
        self.button(1); self.button(0); self.assertEqual(self.s.state, 1)

    def test_fault_does_not_silence_latched_alarm(self):
        self.prediction(0); self.button(0); self.prediction(2); self.prediction(255)
        self.assertEqual(self.s.state, 2)
        self.button(1); self.button(0); self.assertEqual(self.s.state, 0)

    def test_diagnostics_toggle(self):
        self.button(3); self.assertEqual(self.s.diagnostics, 1)
        self.button(3); self.assertEqual(self.s.diagnostics, 0)
