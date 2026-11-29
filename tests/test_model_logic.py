import sys
import unittest
from pathlib import Path
sys.path.insert(0, str(Path(__file__).resolve().parents[1] / 'tools'))
import numpy as np
from train_model import baseline_predict, portable_predict
from ml_features import FEATURE_NAMES

class ModelLogicTests(unittest.TestCase):
    def test_portable_tree_threshold_and_leaves(self):
        tree = {'left':[1,-1,-1], 'right':[2,-1,-1], 'feature':[0,-2,-2],
                'threshold':[1,-2,-2], 'class_index':[0,1,2]}
        self.assertEqual(portable_predict(tree, np.asarray([[1.0],[1.1]], dtype=np.float32)).tolist(), [1,2])
    def test_baseline_threshold_boundaries(self):
        x=np.zeros((3,len(FEATURE_NAMES)),dtype=np.float32)
        x[:, FEATURE_NAMES.index('gyro_magnitude_mean')]=[0,5,10]
        self.assertEqual(baseline_predict(x,5,10).tolist(), [0,1,2])

if __name__ == '__main__': unittest.main()
