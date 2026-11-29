"""Build an anonymized session-count manifest from the frozen results."""
import argparse
import hashlib
import json
from pathlib import Path

def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('--model',type=Path,required=True)
    p.add_argument('--evaluation',type=Path,required=True)
    p.add_argument('--output',type=Path,required=True)
    args=p.parse_args()
    model=json.loads(args.model.read_text(encoding='utf-8'))
    evaluation=json.loads(args.evaluation.read_text(encoding='utf-8'))
    if hashlib.sha256(args.model.read_bytes()).hexdigest() != evaluation['model_sha256']:
        raise ValueError('evaluation does not match model')
    result={'schema': 1, 'window_samples': 100, 'nominal_rate_hz': 50,
            'train_class_counts': model['train_class_counts'], 'test_class_counts': evaluation['test_class_counts'],
            'sessions': model['train_manifest']+evaluation['test_manifest'],
            'note': 'Anonymous aliases only; benchmark sessions omitted; zero accepted means excluded session.'}
    with args.output.open('x',encoding='utf-8') as f: json.dump(result,f,indent=2); f.write('\n')
    print('Anonymized manifest written:', args.output)

if __name__ == '__main__': main()
