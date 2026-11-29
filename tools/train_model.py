"""Freeze a grouped-validation decision tree and threshold baseline from training sessions."""
import argparse
import csv
import json
import platform
import re
import subprocess
import sys
from collections import Counter
from pathlib import Path

import numpy as np
import sklearn
from sklearn.metrics import f1_score
from sklearn.model_selection import StratifiedGroupKFold
from sklearn.tree import DecisionTreeClassifier
from capture_session import LABELS
from ml_features import AXES, FEATURE_NAMES, extract_features
from validate_sessions import inspect_session

SEED = 42
CLASSES = list(LABELS)
TRIAL_PATTERN = re.compile(r'^(stationary|minor|significant)_(train|test)_')
ROOT = Path(__file__).resolve().parents[1]

def discover(root):
    paths = []
    for path in sorted(root.iterdir()):
        if not path.is_dir() or not (path / 'metadata.json').exists(): continue
        meta = json.loads((path / 'metadata.json').read_text(encoding='utf-8-sig'))
        match = TRIAL_PATTERN.match(meta.get('trial_id', ''))
        if match and meta.get('purpose') != 'benchmark' and 'benchmark' not in meta.get('trial_id', '').lower():
            expected_label = {'stationary': 'STATIONARY', 'minor': 'MINOR_DISTURBANCE', 'significant': 'SIGNIFICANT_MOVEMENT'}[match.group(1)]
            if meta.get('label') != expected_label or meta.get('split') != match.group(2):
                raise ValueError('trial name conflicts with recorded label or split')
            paths.append(path)
    if not paths: raise ValueError('no dataset sessions found')
    result = subprocess.run([sys.executable, str(ROOT / 'tools/validate_sessions.py'), '--require-minimums', *map(str, paths)], capture_output=True, text=True)
    if result.returncode: raise ValueError('aggregate validation failed:\n' + result.stdout + result.stderr)
    return paths

def load_split(paths, split):
    features, labels, groups = [], [], []
    manifest = []
    # Alias is deterministic, but does not disclose private session or trial identifiers.
    selected = []
    for path in paths:
        meta, total, errors = inspect_session(path)
        if errors or not meta or meta.get('schema') != 3 or meta.get('_accepted_windows') is None:
            raise ValueError('invalid or unreviewed schema 3 session')
        if meta['split'] == split:
            selected.append((meta['trial_id'], path, meta, total))
    for number, (_, path, meta, total) in enumerate(sorted(selected), 1):
        accepted = meta['_accepted_windows']
        manifest.append({'session': f'{split}_{number:02d}', 'class': meta['label'], 'split': split,
                         'accepted_windows': len(accepted), 'excluded_windows': total-len(accepted)})
        if not accepted: continue
        with (path / 'samples.csv').open(newline='', encoding='utf-8-sig') as f: rows = list(csv.DictReader(f))
        for n in accepted:
            window = rows[(n-1)*100:n*100]
            features.append(extract_features([[row[k] for k in AXES] for row in window]))
            labels.append(CLASSES.index(meta['label']))
            groups.append(meta['session_id'])
    return np.asarray(features, dtype=np.float32), np.asarray(labels), np.asarray(groups), manifest

def baseline_predict(x, low, high):
    values = x[:, FEATURE_NAMES.index('gyro_magnitude_mean')]
    return np.where(values < low, 0, np.where(values < high, 1, 2))

def tune_baseline(x, y):
    values = x[:, FEATURE_NAMES.index('gyro_magnitude_mean')]
    # Candidate thresholds are computed solely from the current training partition.
    candidates = np.unique(np.quantile(values, np.linspace(.05, .95, 37)))
    best = None
    for i, low in enumerate(candidates):
        for high in candidates[i+1:]:
            score = f1_score(y, baseline_predict(x, low, high), labels=[0,1,2], average='macro', zero_division=0)
            if best is None or score > best[0]: best = (score, float(low), float(high))
    if best is None: raise ValueError('not enough distinct baseline values')
    return best[1:]

def portable_predict(tree, x):
    output = []
    for sample in x:
        node = 0
        while tree['left'][node] != -1:
            # Promote the float32 input to Python float before comparing with the
            # stored double threshold, matching scikit-learn's tree semantics.
            node = tree['left'][node] if float(sample[tree['feature'][node]]) <= tree['threshold'][node] else tree['right'][node]
        output.append(tree['class_index'][node])
    return np.asarray(output)

def freeze(paths):
    x, y, groups, train_manifest = load_split(paths, 'train')
    if set(y) != {0,1,2}: raise ValueError('training set must contain all classes')
    splitter = StratifiedGroupKFold(n_splits=4, shuffle=True, random_state=SEED)
    folds = list(splitter.split(x, y, groups))
    for tr, val in folds:
        if set(groups[tr]) & set(groups[val]) or set(y[tr]) != {0,1,2} or set(y[val]) != {0,1,2}:
            raise ValueError('grouped fold is not class-complete and disjoint')
    results = []
    for depth in (2,3,4):
        for leaf in (2,4,8):
            scores = []
            for tr, val in folds:
                model = DecisionTreeClassifier(max_depth=depth, min_samples_leaf=leaf, random_state=SEED)
                model.fit(x[tr], y[tr])
                scores.append(f1_score(y[val], model.predict(x[val]), labels=[0,1,2], average='macro', zero_division=0))
            results.append({'max_depth': depth, 'min_samples_leaf': leaf, 'fold_macro_f1': [float(s) for s in scores], 'mean_macro_f1': float(np.mean(scores))})
    best = max(results, key=lambda r: (r['mean_macro_f1'], -r['max_depth'], r['min_samples_leaf']))
    baseline_scores = []
    for tr, val in folds:
        low, high = tune_baseline(x[tr], y[tr])
        baseline_scores.append(float(f1_score(y[val], baseline_predict(x[val], low, high), labels=[0,1,2], average='macro', zero_division=0)))
    low, high = tune_baseline(x, y)
    model = DecisionTreeClassifier(max_depth=best['max_depth'], min_samples_leaf=best['min_samples_leaf'], random_state=SEED).fit(x,y)
    t = model.tree_
    tree = {'left': t.children_left.tolist(), 'right': t.children_right.tolist(), 'feature': t.feature.tolist(),
            'threshold': t.threshold.tolist(), 'class_index': np.argmax(t.value[:,0,:], axis=1).tolist()}
    if not np.array_equal(portable_predict(tree, x), model.predict(x)): raise ValueError('portable tree differs from sklearn on training data')
    return {'format': 1, 'seed': SEED, 'classes': CLASSES, 'features': list(FEATURE_NAMES), 'tree': tree,
            'tree_depth': int(model.get_depth()), 'node_count': int(t.node_count), 'leaf_count': int(model.get_n_leaves()),
            'selection': best, 'training_cv': results, 'baseline': {'feature': 'gyro_magnitude_mean', 'thresholds_dps': [low,high], 'fold_macro_f1': baseline_scores},
            'versions': {'python': platform.python_version(), 'numpy': np.__version__, 'sklearn': sklearn.__version__},
            'train_windows': len(y), 'train_class_counts': {CLASSES[i]: int(sum(y==i)) for i in range(3)},
            'train_manifest': train_manifest}

def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--sessions', type=Path, default=ROOT/'data/sessions')
    parser.add_argument('--output', required=True, type=Path)
    args = parser.parse_args()
    result = freeze(discover(args.sessions))
    args.output.parent.mkdir(parents=True, exist_ok=True)
    serialized = json.dumps(result, indent=2) + '\n'
    with args.output.open('x', encoding='utf-8') as f: f.write(serialized)
    print('Frozen model written:', args.output, 'nodes:', result['node_count'], 'depth:', result['tree_depth'])

if __name__ == '__main__': main()
