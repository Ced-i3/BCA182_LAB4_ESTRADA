"""Save an operator's explicit review of non-overlapping 2-second windows."""
import argparse
import json
from pathlib import Path
from validate_sessions import inspect_session

def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('session', type=Path)
    p.add_argument('--accept', required=True, help='Comma-separated 1-based window numbers; use none to reject all')
    args = p.parse_args()
    meta, windows, errors = inspect_session(args.session)
    if not meta or errors:
        p.error('session failed technical validation: ' + '; '.join(errors))
    try:
        accepted = [] if args.accept == 'none' else [int(x) for x in args.accept.split(',')]
        if len(set(accepted)) != len(accepted) or any(i < 1 or i > windows for i in accepted): raise ValueError()
    except ValueError:
        p.error('accept must contain distinct window numbers within the session or none')
    path = args.session / 'window_review.json'
    try:
        with path.open('x', encoding='utf-8') as f:
            json.dump({'reviewed': True, 'total_windows': windows, 'accepted_windows': sorted(accepted)}, f, indent=2)
            f.write('\n')
    except FileExistsError:
        p.error('review already exists; preserve it and review any correction manually')
    print(f'Review saved: {len(accepted)} accepted, {windows-len(accepted)} excluded.')

if __name__ == '__main__':
    main()
