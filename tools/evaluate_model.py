"""Evaluate a previously frozen model and baseline on held-out sessions."""
import argparse
import json
import hashlib
from pathlib import Path
import numpy as np
from sklearn.metrics import accuracy_score, classification_report, confusion_matrix, f1_score
from ml_features import FEATURE_NAMES
from train_model import ROOT, CLASSES, discover, load_split, portable_predict, baseline_predict

def metrics(y, prediction):
    return {'accuracy': float(accuracy_score(y,prediction)),
            'confusion_matrix': confusion_matrix(y,prediction,labels=[0,1,2]).tolist(),
            'per_class': classification_report(y,prediction,labels=[0,1,2],target_names=CLASSES,output_dict=True,zero_division=0),
            'macro_f1': float(f1_score(y,prediction,labels=[0,1,2],average='macro',zero_division=0)),
            'stationary_to_significant': int(np.sum((y==0)&(prediction==2))),
            'minor_to_significant': int(np.sum((y==1)&(prediction==2))),
            'significant_missed': int(np.sum((y==2)&(prediction!=2)))}

def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('--sessions', type=Path, default=ROOT/'data/sessions')
    p.add_argument('--model', type=Path, required=True)
    p.add_argument('--output', type=Path, required=True)
    args=p.parse_args()
    if args.output.exists(): raise FileExistsError('refusing to overwrite evaluation')
    frozen=json.loads(args.model.read_text(encoding='utf-8'))
    if frozen['classes'] != CLASSES or frozen['features'] != list(FEATURE_NAMES): raise ValueError('model feature or class mismatch')
    paths=discover(args.sessions)
    _, _, train_groups, _=load_split(paths,'train')
    x, y, test_groups, manifest=load_split(paths,'test')
    if set(train_groups) & set(test_groups): raise ValueError('session crosses train/test boundary')
    if set(y) != {0,1,2}: raise ValueError('test classes incomplete')
    tree_prediction=portable_predict(frozen['tree'],x)
    baseline_prediction=baseline_predict(x,*frozen['baseline']['thresholds_dps'])
    result={'model_sha256': hashlib.sha256(args.model.read_bytes()).hexdigest(), 'classes': CLASSES, 'test_windows': len(y), 'test_class_counts': {CLASSES[i]: int(sum(y==i)) for i in range(3)},
            'test_manifest': manifest, 'tree': metrics(y,tree_prediction), 'baseline': metrics(y,baseline_prediction)}
    args.output.parent.mkdir(parents=True,exist_ok=True)
    with args.output.open('x',encoding='utf-8') as f: json.dump(result,f,indent=2); f.write('\n')
    print('Held-out evaluation written:',args.output)
    for name in ('tree','baseline'):
        print(name, 'accuracy', result[name]['accuracy'], 'macro_f1', result[name]['macro_f1'], 'confusion',result[name]['confusion_matrix'])

if __name__ == '__main__': main()
