# SPDX-License-Identifier: Apache-2.0
"""Aggregate manually observed, non-identifying lab results. Never opens a radio or marks a release."""
import json
from pathlib import Path
from statistics import median

import project

PROFILE=json.loads((Path(__file__).resolve().parents[1]/'protocol/profile.json').read_text(encoding='utf-8'))
TESTS=tuple('T%02d'%i for i in range(1,13))
OS=('android','ios')
STAGES=('prepare','confirm','transfer','validate','commit','first_play')
METRICS=tuple(name+'_ms' for name in STAGES)+('min_heap_bytes','largest_free_bytes','stack_free_bytes',
                                              'att_mtu','retries','cancel_ms')
ROW=dict(platform=None,level=None,board=None,played=None,**dict.fromkeys(METRICS))
NOVICE=dict(platform=None,minutes=None,played=None,help=None,blocked=None)
MAX_BYTES=512*1024


def new():
    return dict(schema=1,kit=PROFILE['version'],wire=PROFILE['wire'],sample=PROFILE['sample']['sha256'],
                mode='unverified',checks={t:'unverified' for t in TESTS},
                lost_records=None,unapproved_access=None,
                connections=[dict(ROW,platform=os) for os in OS for _ in range(5)],
                beginners=[dict(NOVICE) for _ in range(3)])


def create(file):
    file.parent.mkdir(parents=True,exist_ok=True)
    with file.open('x',encoding='utf-8') as out:
        json.dump(new(),out,ensure_ascii=False,indent=2)
        out.write('\n')
    print('Created empty trial sheet. Do not include names or serial numbers.')


def require(ok):
    if not ok:
        raise ValueError('Unexpected trial field, type or value. See docs/TESTING.md.')


def integer(value, low=0, high=2**31-1):
    require(value is None or (type(value) is int and low<=value<=high))


def check(report):
    """No notes, arbitrary identifiers, board fingerprints, file names or data packets."""
    expected=new()
    require(type(report) is dict and set(report)==set(expected))
    for name in ['schema','kit','wire','sample']:
        require(type(report[name]) is type(expected[name]) and report[name]==expected[name])
    require(report['mode'] in ('unverified','simulation','physical'))
    checks=report['checks']
    require(type(checks) is dict and set(checks)==set(TESTS))
    require(all(v in ('unverified','blocked','failed','observed','retest') for v in checks.values()))
    for key in ('lost_records','unapproved_access'):
        integer(report[key],0,1000000)
    for key,proto in [('connections',ROW),('beginners',NOVICE)]:
        require(type(report[key]) is list and len(report[key])<=100)
        for row in report[key]:
            require(type(row) is dict and set(row)==set(proto))
            require(row['platform'] in (*OS,None))
            require(row['played'] is None or type(row['played']) is bool)
            if key=='connections':
                integer(row['level'],1,999)
                require(row['board'] in ('s3','bluez','other',None))
                for field in METRICS:
                    integer(row[field],23,517) if field=='att_mtu' else integer(row[field])
            else:
                integer(row['minutes'],1,1440)
                integer(row['help'],0,1000)
                require(row['blocked'] in (None,'none','setup','usb','permissions','search',
                                           'approval','transfer','play','other'))
    return report


def summary(report):
    p=check(report)
    result=dict(mode=p['mode'],observations={},beginners_within_target=0,missing=[])
    missing=result['missing']
    if p['mode']!='physical':
        missing.append('physical measurements')
    if any(r['platform'] is None for r in p['connections']):
        missing.append('connection without platform')
    for os in OS:
        rows=[r for r in p['connections'] if r['platform']==os]
        minimum=26 if os=='android' else 15
        done=[r for r in rows if r['played'] is True and None not in r.values() and
              r['level']>=minimum and
              min(r[k] for k in ('transfer_ms','min_heap_bytes','largest_free_bytes','stack_free_bytes'))>0]
        bad=sum(r['played'] is False for r in rows)
        if len(done)<5 or len(done)!=len(rows):
            missing.append(os+' connections')
        result['observations'][os]=dict(completed=len(done),failed=bad,incomplete=len(rows)-len(done)-bad,
            levels=sorted({r['level'] for r in done}),minimum_observed=any(r['level']==minimum for r in done),
            metrics={k:dict(min=min(values),median=median(values),max=max(values)) for k in METRICS
                     if (values:=[r[k] for r in done])})
    beginners=sum(row['platform'] in OS and row['played'] is True and row['help']==0 and
                  row['minutes'] is not None and row['minutes']<=30 and row['blocked']=='none'
                  for row in p['beginners'])
    result['beginners_within_target']=beginners
    if beginners<3 or beginners!=len(p['beginners']):
        missing.append('first playback by three beginners')
    for k in ('lost_records','unapproved_access'):
        if p[k]!=0:
            missing.append(k)
    missing.extend(k for k in TESTS if p['checks'][k]!='observed')
    # Observations are supplied by a tester, never proof of certification.
    result['decision']='incomplete' if missing else 'ready for human review'
    return result


def show(file,strict):
    if not file.is_file() or file.stat().st_size>MAX_BYTES:
        raise ValueError('Use a trial sheet of at most 512 KiB')
    try:
        raw=json.loads(file.read_text(encoding='utf-8'),object_pairs_hook=project.unique)
    except (ValueError, RecursionError):
        raise ValueError('Invalid trial JSON') from None
    out=summary(raw)
    print(json.dumps(out,indent=2))
    if strict and out['missing']:
        raise SystemExit(2)
