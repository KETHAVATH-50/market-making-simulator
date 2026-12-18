import csv
from collections import defaultdict
from statistics import mean
from visual import line_chart, table, write_page

def read(name):
    with open('results/'+name+'.csv') as f:
        return list(csv.DictReader(f))

runs, paths = read('runs'),read('path')
groups=defaultdict(list)
for r in runs:
    groups[r['regime'],r['lag'],r['policy']].append(r)
rows=[]
for k,group in groups.items():
    avg=lambda col: mean(float(r[col]) for r in group)
    ratio=lambda n,d: avg(n)/avg(d) if avg(d) else None
    rate=ratio('filled_events','active_events')
    mark=ratio('markout_sum','markout_count')
    rows.append([*k,f"{avg('equity_ct')/100:.2f}",f"{avg('mean_abs_position'):.2f}",
                 f"{avg('drawdown_ct')/100:.2f}",f"{rate:.1%}" if rate is not None else 'n/a',
                 f'{mark:.2f}' if mark is not None else 'n/a'])
header=['Regime','Lag','Policy','P&L','Mean |pos|','Drawdown','Fill rate','Markout']
with open('results/summary.csv','w',newline='') as f:
    writer=csv.writer(f)
    writer.writerows([header]+rows)
for row in [header]+rows:
    print(' '.join(row))
r=runs[0]
content=f"""<p>For each market regime, both policies face the same {len(next(iter(groups.values())))} seeded paths
of {r['steps']} events. The position limit is {r['limit']} units. A fill costs {int(r['fee_ct'])/100:g} ticks per unit.</p>"""
content+=table(header,rows)
content+='<p>Lag counts events. Profit and maximum drawdown are means in ticks, marked to the synthetic reference. Fill rate is the fraction of events with at least one active quote that result in a strategy fill. Markout averages the signed change from execution price to the reference five events later, before fees. These last two metrics pool eligible observations.</p>'
for regime in ['balanced','falling','volatile']:
    for col,label,unit,scale in [('position','Inventory','units',1),('equity_ct','Marked P&L','ticks',100)]:
        series={policy:[int(r[col])/scale for r in paths if r['regime']==regime and r['lag']=='0' and r['policy']==policy] for policy in ['fixed','inventory']}
        content+=line_chart(f'{regime.title()} · {label}',series,f'{unit} by event, seed 100, lag 0')
content+='<p>All flow is synthetic. Unchanged orders retain queue priority. Terminal inventory is marked without liquidation. Aggressors do not adapt to the strategy. Results describe this model only.</p>'
write_page('results/report.html','Does quoting differently reduce inventory risk?','MARKET MAKING     ·     SYNTHETIC EXPERIMENT',content)
