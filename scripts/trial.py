# SPDX-License-Identifier: Apache-2.0
"""Check a local wire 2 field sheet. This command never connects to devices."""
import json
import os
import stat
from statistics import median

import distribution
import fixture

MAX_BYTES = 512 * 1024
MINIMUM = {'android': 26, 'ios': 15}
CASES = tuple(f'T{i:02d}' for i in range(1, 13))
STATES = ('unverified', 'simulation', 'blocked', 'failed', 'retest', 'observed')
MODES = ('unverified', 'simulation', 'physical')
METRICS = ('prepare_ms', 'confirm_ms', 'transfer_ms', 'validate_ms', 'commit_ms',
           'first_play_ms', 'min_heap_bytes', 'largest_free_bytes', 'stack_free_bytes',
           'retries', 'cancel_ms')
FLAGS = ('registered', 'rejected', 'reconnected', 'sample_ok')
LINK = dict(mode='unverified', level=None, board=None, stack=None, att_mtu=None,
            **dict.fromkeys(FLAGS + METRICS))
BEGINNER = dict(mode='unverified', platform=None, seconds=None, played=None, help=None, blocked=None)


def blank():
    files = distribution.collect(distribution.ROOT)
    return dict(schema=2, wire=2, kit=distribution.VERSION,
                sdk_sha256=distribution.digest(distribution.archive(files)), sample_sha256=fixture.SHA,
                checks=dict.fromkeys(CASES, 'unverified'), lost_records=None, unapproved_access=None,
                connections={os_name: [LINK.copy() for _ in range(5)] for os_name in MINIMUM},
                beginners=[BEGINNER.copy() for _ in range(3)])


def create(path):
    if path.suffix != '.json':
        raise ValueError('Choose a new .json file for local observations.')
    data = json.dumps(blank(), indent=2) + '\n'
    path.parent.mkdir(mode=0o700, parents=True, exist_ok=True)
    with os.fdopen(os.open(path, os.O_CREAT | os.O_EXCL | os.O_WRONLY, 0o600), 'w', encoding='utf-8') as f:
        f.write(data)


def require(ok, where):
    if not ok:
        raise ValueError('Check ' + where + ' in the field sheet. See docs/TESTING.md.')


def unique(pairs):
    fields = dict(pairs)
    require(len(fields) == len(pairs), 'duplicate fields')
    return fields


def load(path):
    info = path.lstat()
    require(stat.S_ISREG(info.st_mode) and info.st_size <= MAX_BYTES, 'file type or size')
    with path.open('rb') as f:
        require(os.path.samestat(info, os.fstat(f.fileno())), 'file identity')
        raw = f.read(MAX_BYTES + 1)
    require(len(raw) == info.st_size, 'file size')
    try:
        return json.loads(raw.decode('utf-8'), object_pairs_hook=unique,
                          parse_constant=lambda _: require(False, 'number'))
    except (ValueError, RecursionError):
        raise ValueError('Check field sheet JSON and duplicate fields.') from None


def integer(value, low=0, high=2**31-1):
    return value is None or (type(value) is int and low <= value <= high)


def rows(items, fields, label):
    require(type(items) is list and len(items) <= 100, label)
    for index, row in enumerate(items, 1):
        where = f'{label} row {index}'
        require(type(row) is dict and row.keys() == fields.keys() and row['mode'] in MODES, where)
        yield row, where


def connections(items, platform, stacks, missing):
    complete = []
    failed = simulated = 0
    for row, where in rows(items, LINK, platform):
        require(row['board'] in (None, 'example', 'independent'), where + ' board')
        require(row['stack'] in (None, 'nimble', 'bluez', 'bluedroid', 'corebluetooth', 'zephyr', 'other'),
                where + ' stack')
        require(integer(row['level'], 1, 999) and integer(row['att_mtu'], 23, 517), where + ' level/att_mtu')
        for name in FLAGS:
            require(row[name] is None or type(row[name]) is bool, where + ' ' + name)
        for name in METRICS:
            require(integer(row[name]), where + ' ' + name)
        if row['mode'] == 'simulation':
            simulated += 1
        elif row['mode'] != 'physical':
            continue
        elif any(row[name] is False for name in FLAGS):
            failed += 1
        elif (None not in row.values() and row['level'] >= MINIMUM[platform]
              and all(row[k] > 0 for k in ('transfer_ms', 'first_play_ms', 'min_heap_bytes',
                                            'largest_free_bytes', 'stack_free_bytes'))):
            complete.append(row)
            stacks.add((row['board'], row['stack']))
    if len(complete) < 5 or len(items) != len(complete):
        missing.append(platform + ' connections')
    metrics = {}
    if complete:
        for key in (*METRICS, 'att_mtu'):
            values = [r[key] for r in complete]
            metrics[key] = dict(min=min(values), median=median(values), max=max(values))
    return dict(completed=len(complete), failed=failed, simulated=simulated,
                incomplete=len(items)-len(complete)-failed-simulated,
                minimum_observed=any(r['level'] == MINIMUM[platform] for r in complete), metrics=metrics)


def summary(sheet):
    expected = blank()
    require(type(sheet) is dict and sheet.keys() == expected.keys(), 'top-level fields')
    for key in ('schema', 'wire', 'kit', 'sdk_sha256', 'sample_sha256'):
        require(type(sheet[key]) is type(expected[key]) and sheet[key] == expected[key], key)
    missing = []
    for key in ('lost_records', 'unapproved_access'):
        require(integer(sheet[key]), key)
        if sheet[key] != 0:
            missing.append(key)
    checks = sheet['checks']
    require(type(checks) is dict and checks.keys() == expected['checks'].keys(), 'checks')
    for case in CASES:
        require(checks[case] in STATES, case)
        if checks[case] != 'observed':
            missing.append(case)
    links = sheet['connections']
    require(type(links) is dict and links.keys() == MINIMUM.keys(), 'connections')
    stacks = set()
    result = {name: connections(links[name], name, stacks, missing) for name in MINIMUM}
    if len({stack for _, stack in stacks}) < 2 or not any(b == 'independent' for b, _ in stacks):
        missing.append('independent stack')
    count = 0
    for row, where in rows(sheet['beginners'], BEGINNER, 'beginners'):
        require(row['platform'] in (None, *MINIMUM) and integer(row['seconds'], 1, 86400)
                and integer(row['help']) and (row['played'] is None or type(row['played']) is bool)
                and row['blocked'] in (None, 'none', 'setup', 'usb', 'permissions', 'search',
                                       'approval', 'transfer', 'play', 'other'), where)
        if (row['mode'] == 'physical' and None not in row.values() and row['seconds'] <= 1800
                and row['played'] and not row['help'] and row['blocked'] == 'none'):
            count += 1
    if count < 3 or count != len(sheet['beginners']):
        missing.append('first playback by three beginners')
    return dict(sdk_sha256=expected['sdk_sha256'], observations=result, beginners_within_target=count,
                missing=missing, decision='incomplete' if missing else 'ready for human review')


def run(args):
    try:
        if args.new:
            create(args.file)
            print('Created empty field sheet. Do not add names, device identifiers or logs.')
            return
        result = summary(load(args.file))
    except FileExistsError:
        raise ValueError('File already exists. Use a new .json file.') from None
    except OSError:
        raise ValueError('Check access to the field sheet and SDK files.') from None
    print(json.dumps(result, indent=2))
    if args.strict and result['missing']:
        raise ValueError('Incomplete field observations.')
