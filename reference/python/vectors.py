# SPDX-License-Identifier: Apache-2.0
"""Read or explicitly regenerate the public wire examples for review."""
import json
import sys

from lxwire import HASH, ROOT, Session, encode

CASES = ROOT/'protocol/cases.json'


def reference():
    groups = []
    read = [2, HASH[:16], 1]
    selected = [1, 0]
    start = [0]
    plans = [
        ('file', 1, True, [
            start, selected, [*read, 0, 8], [*read, 20932, 2048], [3], [3],
            [*read, 0, 8], [4], [8], [7]]),
        ('range', 1, True, [
            start, [1, 1], [*read, 0, 20], selected, [2, bytes(16), 1, 0, 4],
            [2, HASH[:16], 2, 0, 4], [*read, 20935, 1], [*read, 0, 0],
            [*read, 1, 2049], [*read, 0xffffffff, 5], [*read, 256, 1], [0]]),
        ('live', 2, True, [start, selected, [5], [4], [4], [5], [6], [5], [6], [7]]),
        ('refuse', 2, False, [start, [4], [5], [7]]),
        ('both', 3, True, [start, selected, [4], [1, 0], [7], [6], [*read, 0, 12], [7]]),
        ('unknown', 1, True, [start, [0xffffffff], [0x10000], [0x100], [0x18], [7]]),
    ]
    for name, bad in {
        'repeat': '83010100', 'skip': '83010303', 'wrong-major': '83020203',
        'negative': '83010220', 'short-read-id': '8701020240010001',
        'surplus': '8301020300', 'non-minimal': '8301180203', 'unknown-field': '8401020700',
        'indefinite': '9f010203ff', 'tagged': 'c083010203', 'map': 'a10000',
        'missing': '84010201', 'uint64': '8301021b0000000100000000',
        'text-instead-of-index': '840102016130', 'large-array': '9affffffff',
        'cut-id': '87010202500102030405',
    }.items():
        plans.append((name, 1, True, [start, bytes.fromhex(bad)]))
    for name, caps, approve, plan in plans:
        session = Session('Kit A', lambda: True, caps=caps, approve_live=lambda: approve)
        steps = []
        for number, command in enumerate(plan, 1):
            if isinstance(command, bytes):
                request = command
                try:
                    session.handle(request)
                except ValueError:
                    response = None
                else:
                    raise ValueError(name+' must close')
            else:
                request = encode([1, number, *command])
                response = session.handle(request).hex()
            steps.append({'request':request.hex(), 'response':response})
        groups.append({'name':name, 'caps':caps, 'approve_live':approve, 'steps':steps})
    return dict(wire=1, provider='Kit A', sample=HASH.hex(), groups=groups)


if __name__=='__main__':
    values=reference()
    if sys.argv[1:]==['--write']:
        CASES.write_text(json.dumps(values,indent=2)+'\n',encoding='utf-8')
    elif sys.argv[1:] or values!=json.loads(CASES.read_text(encoding='utf-8')):
        raise SystemExit('reference mismatch, review profile and vectors')
    print('ok  independent Python provider · %d scenarios, %d exchanges' %
          (len(values['groups']),sum(len(v['steps']) for v in values['groups'])))
