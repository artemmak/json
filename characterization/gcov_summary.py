#!/usr/bin/env python3
"""Merge gcov results from many .gcda files and print the coverage of one header.

Usage: python3 gcov_summary.py <build_dir> <path-suffix> [--uncovered] [--annotate out.txt] [--source file]
Example: python3 gcov_summary.py build include/nlohmann/detail/input/string_scan.hpp --uncovered
"""
import glob, json, os, re, subprocess, sys
from collections import defaultdict

def main():
    args = sys.argv[1:]
    build, suffix = args[0], args[1]
    show_unc = '--uncovered' in args
    annotate = args[args.index('--annotate') + 1] if '--annotate' in args else None
    html_out = args[args.index('--html') + 1] if '--html' in args else None
    lines = defaultdict(int)          # line -> summed execution count
    branches = defaultdict(lambda: defaultdict(int))  # line -> branch idx -> summed taken
    funcs = defaultdict(int)          # (name,start) -> summed
    for gcda in glob.glob(os.path.join(build, '**', '*.gcda'), recursive=True):
        r = subprocess.run([os.environ.get('GCOV', 'gcov'), '--json-format', '--stdout', '-b', '-o', os.path.dirname(os.path.abspath(gcda)), os.path.abspath(gcda)],
                           capture_output=True, text=True)
        for row in r.stdout.splitlines():
            row = row.strip()
            if not row.startswith('{'):
                continue
            data = json.loads(row)
            for f in data.get('files', []):
                if not f['file'].endswith(suffix):
                    continue
                for ln in f['lines']:
                    lines[ln['line_number']] += ln['count']
                    for i, b in enumerate(ln.get('branches', [])):
                        branches[ln['line_number']][i] += b['count']
                for fn in f.get('functions', []):
                    funcs[(re.sub(r'json_abi\w*', 'json_abi', fn['demangled_name']), fn['start_line'])] += fn['execution_count']
    total = len(lines)
    cov = sum(1 for c in lines.values() if c > 0)
    bt = sum(len(v) for v in branches.values())
    bc = sum(1 for v in branches.values() for c in v.values() if c > 0)
    print(f"file: {suffix}")
    print(f"lines:    {cov}/{total} = {100*cov/total:.1f}%" if total else "lines: no data")
    print(f"branches: {bc}/{bt} = {100*bc/bt:.1f}%" if bt else "branches: no data")
    fc = sum(1 for c in funcs.values() if c > 0)
    print(f"functions:{fc}/{len(funcs)} = {100*fc/len(funcs):.1f}%" if funcs else "functions: no data")
    if '--partial' in args:
        part = sorted(l for l, v in branches.items() if any(c == 0 for c in v.values()))
        print('lines with untaken branches:', part)
    if show_unc:
        unc = sorted(l for l, c in lines.items() if c == 0)
        print('uncovered lines:', unc)
        print('uncovered functions:', sorted(f"{n}@{s}" for (n, s), c in funcs.items() if c == 0))
    if html_out:
        import html as _h
        src = args[args.index('--source') + 1]
        text = open(src, encoding='utf-8').read().split('\n')
        rows = []
        for i, t in enumerate(text, 1):
            c = lines.get(i)
            cls = 'n' if c is None else ('miss' if c == 0 else 'hit')
            cnt = '' if c is None else str(c)
            rows.append(f'<tr class="{cls}"><td class="c">{cnt}</td><td class="l">{i}</td><td><pre>{_h.escape(t)}</pre></td></tr>')
        title = f'Покриття {suffix}: рядки {cov}/{total} = {100*cov/total:.1f}%, гілки {bc}/{bt} = {100*bc/bt:.1f}%'
        open(html_out, 'w', encoding='utf-8').write(
            '<!doctype html><meta charset="utf-8"><title>coverage</title><style>body{font-family:sans-serif}'
            'table{border-collapse:collapse;font-size:12px}pre{margin:0;font-family:Menlo,monospace}td{padding:0 6px}'
            '.hit{background:#e6f4e6}.miss{background:#f9d6d6}.n{background:#fff}.c{text-align:right;color:#555}.l{color:#999}</style>'
            f'<h3>{title}</h3><table>' + ''.join(rows) + '</table>')
    if annotate:
        src = args[args.index('--source') + 1]
        text = open(src, encoding='utf-8').read().split('\n')
        with open(annotate, 'w', encoding='utf-8') as out:
            for i, t in enumerate(text, 1):
                c = lines.get(i)
                mark = '        -' if c is None else ('    #####' if c == 0 else f'{c:9d}')
                out.write(f"{mark}: {i:4d}: {t}\n")
if __name__ == '__main__':
    main()
