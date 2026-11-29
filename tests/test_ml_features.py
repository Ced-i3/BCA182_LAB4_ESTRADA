import math
import sys
import unittest
from pathlib import Path
sys.path.insert(0, str(Path(__file__).resolve().parents[1] / 'tools'))
from ml_features import extract_features, FEATURE_NAMES

class FeatureTests(unittest.TestCase):
    def test_constant_and_order(self):
        f = extract_features([[1, 2, 3, 3, 4, 0] for _ in range(100)])
        self.assertEqual(len(f), 20)
        self.assertEqual(FEATURE_NAMES[0], 'ax_g_mean')
        self.assertEqual(f[:6], [1, 0, 0, 2, 0, 0])
        self.assertEqual(f[-2:], [5, 0])
    def test_alternating(self):
        f = extract_features([[(-1)**i, 0, 0, 0, 0, 0] for i in range(100)])
        self.assertEqual(f[0:3], [0, 1, 2])
        self.assertEqual(f[-1], 2)
    def test_invalid(self):
        with self.assertRaises(ValueError): extract_features([[0]*6]*99)
        with self.assertRaises(ValueError): extract_features([[math.nan]*6]*100)

if __name__ == '__main__': unittest.main()
