"""Analyze an explicitly captured inference telemetry log; never opens a port."""
import argparse
import math
import statistics
from pathlib import Path

def analyze(lines, clock_hz):
    if clock_hz <= 0: raise ValueError('clock must be positive')
    records, feedback = {}, {}
    for line in lines:
        parts = line.strip().split(',')
        if parts[0] == 'I':
            if len(parts) != 20: raise ValueError('malformed inference record')
            row = [int(x) for x in parts[1:]]; seq = row[0]
            if seq in records: raise ValueError('duplicate inference sequence')
            records[seq] = row
        elif parts[0] == 'T':
            if len(parts) != 3: raise ValueError('malformed timing record')
            seq, latency = map(int, parts[1:])
            if seq in feedback or latency < 0: raise ValueError('invalid timing record')
            feedback[seq] = latency
    if len(records) < 50: raise ValueError('fewer than 50 inference records')
    sequences = sorted(records)
    if any(b != a+1 for a,b in zip(sequences,sequences[1:])): raise ValueError('missing inference sequence')
    if set(records) != set(feedback): raise ValueError('missing or extra UART timing records')
    for row in records.values():
        if row[1] not in (0,1,2) or row[2] != 100: raise ValueError('invalid or incomplete window')
        if any(row[i] != 0 for i in (5,6,7,8,9,10,13)): raise ValueError('fault, gap, drop or UART counter is nonzero')
        if any(v < 0 for v in row): raise ValueError('negative telemetry value')
    duration = [r[11]*1_000_000/clock_hz for r in records.values()]
    sample = [r[12] for r in records.values()]
    uart = list(feedback.values())
    def summary(values):
        ordered=sorted(values)
        return {'median_us': statistics.median(ordered), 'p95_us': ordered[math.ceil(.95*len(ordered))-1], 'max_us': ordered[-1]}
    return {'valid_executions':len(records), 'inference':summary(duration), 'sample_to_result':summary(sample), 'sample_to_uart_complete':summary(uart)}

def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('log',type=Path); p.add_argument('--clock-hz',type=int,default=168_000_000)
    args=p.parse_args()
    result=analyze(args.log.read_text(encoding='utf-8').splitlines(),args.clock_hz)
    print(result)

if __name__ == '__main__': main()
