import sys
import unittest
from pathlib import Path
sys.path.insert(0, str(Path(__file__).resolve().parents[1] / 'tools'))
from analyze_edge_log import analyze

class EdgeLogTests(unittest.TestCase):
    def test_50_complete_synthetic_records(self):
        lines=[]
        for i in range(50):
            lines.extend([f'I,{i},0,100,1000,2000,0,0,0,0,0,0,1680,1000,0,8000,7000,100,100,100', f'T,{i},3000'])
        r=analyze(lines,168000000)
        self.assertEqual(r['valid_executions'],50); self.assertEqual(r['inference']['median_us'],10)
        self.assertEqual(r['sample_to_uart_complete']['p95_us'],3000)
        with self.assertRaises(ValueError): analyze(lines[:-1],168000000)
        lines[0]=lines[0].replace(',0,0,0,0,0,0,1680',',1,0,0,0,0,0,1680')
        with self.assertRaises(ValueError): analyze(lines,168000000)

if __name__ == '__main__': unittest.main()
