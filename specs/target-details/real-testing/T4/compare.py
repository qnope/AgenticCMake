import sys, re
def parse(path):
    blocks, cur, name = {}, None, None
    for line in open(path):
        m = re.match(r'^target (\S+)', line)
        if m:
            name = m.group(1); blocks[name] = {'head': line.strip(), 'declared': [], 'eff': None}; cur = 'declared'; continue
        if name is None: continue
        if line.startswith('    declared:'): cur = 'declared'; blocks[name]['empty'] = '(empty)' in line; continue
        if line.startswith('    effective:'):
            cur = 'eff'; blocks[name]['eff'] = 'NONE' if 'NONE' in line else []; continue
        if cur == 'declared': blocks[name]['declared'].append(line.rstrip())
        elif isinstance(blocks[name]['eff'], list): blocks[name]['eff'].append(line.rstrip())
    return blocks
n, r = parse(sys.argv[1]), parse(sys.argv[2])
bad = 0
for name, b in n.items():
    if name in r:
        same = b['declared'] == r[name]['declared']
        print(f"{'OK ' if same else 'DIFF'} {name}: declared lines={len(b['declared'])} eff={'NONE' if b['eff']=='NONE' else 'present'} cond_ro={'conditional' in r[name]['head']} ext_ro={'external' in r[name]['head']}")
        bad += not same
    else:
        print(f"{'OK ' if not b['declared'] else 'DIFF'} {name}: not in static read, declared lines={len(b['declared'])} eff={'NONE' if b['eff']=='NONE' else 'present'}")
        bad += bool(b['declared'])
for name, b in r.items():
    if b['eff'] != 'NONE': print('READONLY HAS EFFECTIVE', name); bad += 1
    if name not in n: print('only in readonly:', name, b['head'])
print('bad =', bad)
