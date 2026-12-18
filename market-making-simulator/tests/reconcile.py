"""Reconstruct a detailed seed from external CSVs. Use a temporary output directory."""
import csv
import subprocess
import tempfile
from collections import defaultdict
from pathlib import Path
from math import isclose

binary = Path('build/simulate').resolve()
def key(r):
    return (r['regime'],r['policy'],int(r['lag']))

def check(root,steps,limit,fee,lag):
    def rows(f):
        with (root/'results'/f).open() as s:
            return list(csv.DictReader(s))
    args = ['--steps',str(steps),'--seeds','2','--limit',str(limit),'--fee',str(fee),'--lag',str(lag)]
    subprocess.run([binary]+args,cwd=root,check=True)
    all_runs = rows('runs.csv')
    assert len(all_runs)==24 and all(int(r['max_abs_position'])<=limit for r in all_runs)
    runs = {key(r):r for r in all_runs if r['seed']=='100'}
    assert len(runs)==12
    fills = {}
    for f in rows('fills.csv'):
        k = key(f),int(f['step'])
        assert k not in fills and int(f['qty'])==1
        fills[k]=f
    paths = defaultdict(list)
    for r in rows('path.csv'):
        paths[key(r)].append(r)
    seen = {}
    for k,run in runs.items():
        path=paths[k]
        assert len(path)==steps
        pos=cash=peak=dd=worst=abs_sum=volume=marks=markout=active=0
        for t,r in enumerate(path):
            assert t == int(r['step'])
            flow = (int(r['ref']),r['taker_buy'],r['size'])
            assert seen.setdefault((k[0],t),flow)==flow
            if int(r['bid']) or int(r['ask']):
                active += 1
            if t<k[2]:
                assert int(r['bid'])==int(r['ask'])==0
            f = fills.pop((k,t),None)
            if f:
                sign = 1 if f['side']=='BUY' else -1
                price = int(f['price'])
                assert price==int(r['bid' if sign==1 else 'ask'])
                assert int(r['taker_buy']) == int(sign<0)
                pos += sign
                volume += 1
                cash -= sign*price*100+fee
                if t+5<steps:
                    marks+=1
                    markout+=sign*(int(path[t+5]['ref'])-price)
            equity = cash+pos*flow[0]*100
            assert (pos,cash,equity)==tuple(int(r[x]) for x in ['position','cash_ct','equity_ct'])
            peak=max(peak,equity)
            dd=max(dd,peak-equity)
            abs_sum+=abs(pos)
            worst=max(worst,abs(pos))
        want = dict(equity_ct=equity,volume=volume,max_abs_position=worst,drawdown_ct=dd,
                    active_events=active,filled_events=volume,markout_sum=markout,markout_count=marks)
        assert all(int(run[col])==v for col,v in want.items())
        assert isclose(float(run['mean_abs_position']),abs_sum/steps)
    assert not fills
    assert all(int(r['bid'])<int(r['ask']) for r in rows('quotes.csv'))
    if steps==1000:
        assert int(runs['balanced','fixed',0]['equity_ct'])==139620
        assert int(runs['balanced','inventory',0]['equity_ct'])==138542

with tempfile.TemporaryDirectory() as d:
    root = Path(d)
    (root/'results').mkdir()
    check(root,1000,12,2,3)
    check(root,250,1,31,7)
    assert subprocess.run([binary,'--limit','0'],cwd=root,capture_output=True).returncode
print('Reconciled 24 seed-100 paths, including high-fee and one-unit risk tests.')
