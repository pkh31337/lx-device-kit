#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Optional PC replacement for a phone. Select only an owned lab peripheral.
Reads only the known 10-second sample, never writes a file to the device.
"""
import argparse
import asyncio
from pathlib import Path
import sys
import time

from bleak import BleakClient, BleakScanner
from bleak.exc import BleakError
from OpenSSL import SSL
from lxwire import SERVICE, BOOT, RX, TX
from tone import SAMPLE
from session import Reader, pins
from tlsio import Channel, Identity


def fragment(hello, mtu=23):
    if (len(hello)!=6 or hello[:4]!=b'LX\x02\x00' or type(mtu) is not int or mtu<23):
        raise ValueError('wrong ATT or bootstrap')
    offered=int.from_bytes(hello[4:], 'big')
    if not 20<=offered<=512:
        raise ValueError('wrong fragment limit')
    return min(mtu-3, offered)


class Link:
    def __init__(self):
        # One wire 2 response plus TLS overhead can span more than 200 indications.
        self.queue=asyncio.Queue(maxsize=416)
        self.closed=False
        self.inflight=0
        self.fragment=20

    def stop(self, *_):
        self.closed=True
        if not self.queue.full():
            self.queue.put_nowait(b'')

    def value(self, characteristic, data):
        if self.closed:
            return
        if not 1<=len(data)<=512 or self.queue.full() or self.inflight + len(data)>32768:
            self.stop()
            return
        self.queue.put_nowait(bytes(data))
        self.inflight+=len(data)

    async def attach(self, client):
        matches=[s for s in client.services if s.uuid.lower()==SERVICE]
        if len(matches)!=1:
            raise ValueError('unexpected service count')
        def required(uuid,mode):
            all_matches=[c for s in client.services for c in s.characteristics if c.uuid.lower()==uuid]
            if (len(all_matches)!=1 or all_matches[0] not in matches[0].characteristics
                    or mode not in all_matches[0].properties):
                raise ValueError('missing or ambiguous characteristic')
            return all_matches[0]
        boot=required(BOOT,'read')
        self.rx=required(RX,'write')
        self.tx=required(TX,'indicate')
        hello=bytes(await client.read_gatt_char(boot))
        self.fragment=fragment(hello, getattr(client, 'mtu_size', 23))
        self.client=client
        await client.start_notify(self.tx,self.value)

    async def send(self, data):
        if self.closed:
            raise ConnectionError('closed')
        if not 0 < len(data) <= self.fragment:
            raise ValueError('oversized ATT write')
        await self.client.write_gatt_char(self.rx,data,response=True)

    async def receive(self):
        if self.closed:
            raise ConnectionError('closed')
        part=await self.queue.get()
        self.inflight-=len(part)
        return part


async def read(identity, link, approve, *, enroll, revoke=False, progress=None):
    channel=Channel(identity,link,enrollment=enroll,limit=link.fragment)
    try:
        await channel.handshake()
        if enroll:
            if not await approve(channel.peer,identity.digest):
                raise PermissionError('declined')
            # Persist the pending identity before OPEN. A lost first reply can
            # then be retried only against that exact same certificate.
            identity.enroll(channel.peer)
        app=Reader(channel)
        await app.open()
        if revoke:
            await app.ask(7)
            identity.forget(channel.peer)
            return None
        before=time.monotonic()
        await app.sample(SAMPLE,progress)
        return (app.name,time.monotonic()-before)
    finally:
        await channel.close()


async def main(args):
    identity=Identity(args.home,server=False)
    if args.forget:
        peer=identity.pinned()
        if peer and input('Forget the local pin only? Type FORGET: ')=='FORGET':
            identity.forget(peer)
        return
    if args.pair!=(identity.pinned() is None):
        raise ValueError('use --pair only on first enrollment')
    if not sys.stdin.isatty():
        raise ValueError('local terminal required')
    found=await BleakScanner.discover(timeout=6,return_adv=True,service_uuids=[SERVICE])
    rows=[(device,adv) for device,adv in found.values() if SERVICE in adv.service_uuids]
    if not rows:
        raise ValueError('no development service')
    for i,(_,adv) in enumerate(rows,1):
        print('Candidate %d (%d dBm)'%(i,adv.rssi))
    chosen=int(input('Select your lab board by number or Ctrl-C to quit: '))
    if not 1<=chosen<=len(rows):
        raise ValueError('invalid selection')
    if args.revoke and input('Revoke this client on the board as well? Type REVOKE: ')!='REVOKE':
        return
    link=Link()
    async def allow(board, phone):
        pins(board,phone)
        if await asyncio.to_thread(input,'If BOTH match the local console, type YES: ')!='YES':
            return False
        print('Approve on the device now.',flush=True)
        return True
    def draw(n,total):
        print('Received %d / %d bytes'%(n,total),end='\r',flush=True)
    async with BleakClient(rows[chosen-1][0], disconnected_callback=link.stop,timeout=20) as client:
        await link.attach(client)
        result=await read(identity,link,allow,enroll=args.pair,revoke=args.revoke,progress=draw)
        if result:
            print('\n%s · verified %d sample bytes in %.3f s after OPEN'%
                  (result[0],len(SAMPLE),result[1]))
        else:
            print('Both grants removed')


if __name__=='__main__':
    ap=argparse.ArgumentParser(description=__doc__)
    ap.add_argument('--home',required=True,type=Path)
    group=ap.add_mutually_exclusive_group()
    group.add_argument('--pair',action='store_true')
    group.add_argument('--revoke',action='store_true')
    group.add_argument('--forget',action='store_true')
    try:
        asyncio.run(main(ap.parse_args()))
    except KeyboardInterrupt:
        pass
    except (OSError,SSL.Error,BleakError,ValueError,TimeoutError) as error:
        raise SystemExit('Stopped. Verify firmware, both fingerprints and permissions. '+type(error).__name__)
