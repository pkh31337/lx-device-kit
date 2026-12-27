# SPDX-License-Identifier: Apache-2.0
"""No D-Bus, network or radio. Simulate the device methods and a Bleak client."""
import asyncio
from pathlib import Path
import tempfile
import time
from types import SimpleNamespace
import unittest

from dbus_next import DBusError, Variant
from dbus_next.service import ServiceInterface
from OpenSSL import SSL

import bluez
from apple_pipe import Pipe
from session import serve
import reader
from lxwire import BOOT, RX, TX, SERVICE
from tone import SAMPLE
from tlsio import Identity


def invoke(interface, name, *args):
    m,=[m for m in ServiceInterface._get_methods(interface) if m.name==name]
    return m.fn(interface,*args)


class SimulatedGatt:
    device='/org/bluez/hci1/dev_simulated'
    def __init__(self, server):
        self.server=server
        self.exports=bluez.exports(server)
        self.boot,self.rx,self.tx=(self.exports[bluez.SVC+'/char'+str(i)] for i in range(3))
        self.ad=self.exports[bluez.AD]
        self.services=[SimpleNamespace(uuid=SERVICE,characteristics=[
            SimpleNamespace(uuid=c.UUID,properties=list(c.Flags))
            for c in (self.boot,self.rx,self.tx)])]
        self.confirms=self.writes=0
        self.options={'device':Variant('o',self.device),'offset':Variant('q',0),
                      'type':Variant('s','request')}

    async def read_gatt_char(self, attr):
        assert attr.uuid==BOOT
        return invoke(self.boot,'ReadValue',self.options)

    async def start_notify(self, attr, callback):
        assert attr.uuid==TX
        def indicate(changes):
            if 'Value' in changes:
                assert self.server.pending and 0<len(changes['Value'])<=20
                callback(attr,changes['Value'])
                self.confirms+=1
                invoke(self.tx,'Confirm')
        self.tx.emit_properties_changed=indicate
        invoke(self.tx,'StartNotify')

    async def write_gatt_char(self, attr, data, response):
        assert attr.uuid==RX and response is True and 0<len(data)<=20
        self.writes+=1
        # Each ATT write with response yields to the peer before returning.
        await asyncio.sleep(0)
        invoke(self.rx,'WriteValue',bytes(data),self.options)


class FragmentTests(unittest.IsolatedAsyncioTestCase):
    def test_att_and_device_ceiling(self):
        boot=bytes.fromhex('4c5802000200')
        for mtu, expected in ((23,20),(120,117),(247,244),(512,509),(517,512)):
            self.assertEqual(reader.fragment(boot,mtu),expected)
        self.assertEqual(reader.fragment(boot[:4]+b'\x00\x14',517),20)
        for bad,mtu in [(boot,22),(boot,None),(boot[:5],23),(boot[:4]+b'\0\x13',23),
                        (boot[:4]+b'\x02\x01',23),(b'LX\x01'+boot[3:],23)]:
            with self.assertRaises(ValueError):
                reader.fragment(bad,mtu)

    async def test_bad_write_does_not_reach_transport(self):
        link=reader.Link()
        for n in [0,21]:
            with self.assertRaises(ValueError):
                await link.send(bytes(n))


class Connections(unittest.IsolatedAsyncioTestCase):
    async def asyncSetUp(self):
        tmp=tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.root=Path(tmp.name)
        self.board=Identity(self.root/'board',server=True)
        self.phone=Identity(self.root/'phone',server=False)

    async def session(self, pair, *, approve_app=True, approve_device=True, revoke=False):
        board=bluez.Link()
        client=SimulatedGatt(board)
        link=reader.Link()
        await link.attach(client)
        pins=[]
        async def device_yes():
            self.assertEqual(pins,[(self.board.digest,self.phone.digest)])
            return approve_device
        async def phone_yes(a,b):
            self.assertEqual((a,b),(self.board.digest,self.phone.digest))
            return approve_app
        job=asyncio.create_task(bluez.one_session(board,self.board,'Lab 9',time.monotonic()+30,
            lambda a,b:pins.append((a,b)),device_yes))
        job.add_done_callback(lambda _:link.stop())
        steps=[]
        try:
            answer=await asyncio.wait_for(reader.read(self.phone,link,phone_yes,enroll=pair,
                revoke=revoke,progress=lambda at,total:steps.append(at)),12)
            if not revoke:
                self.assertEqual(answer[0],'Lab 9')
                self.assertEqual(steps[-1],len(SAMPLE))
                self.assertGreaterEqual(client.confirms,len(SAMPLE)//20)
                self.assertEqual(bool(pins),pair)
            self.assertGreater(client.writes,0)
        finally:
            board.stop()
            result=await asyncio.gather(job,return_exceptions=True)
            if approve_app and approve_device and isinstance(result[0],Exception) and not isinstance(
                    result[0],(SSL.ZeroReturnError,ConnectionError)):
                raise result[0]

    async def test_recording_profile_over_queued_indications(self):
        for mtu, first, remove in [(23, True, False), (185, False, False), (517, False, True)]:
            link = reader.Link()
            pipe = Pipe(lambda data: (link.value(None, data), True)[1])
            link.fragment = reader.fragment(pipe.bootstrap('peer'), mtu)
            self.assertTrue(pipe.subscribe('peer', mtu - 3))
            central = SimpleNamespace(fragment=link.fragment, receive=link.receive)
            async def write(data):
                pipe.accept('peer', data)
            central.send = write
            async def consent(*args):
                return True
            job = asyncio.create_task(serve(self.board, pipe, 'Lab 9', time.monotonic() + 30,
                lambda *_: None, consent, pipe.limit, recorder=True))
            job.add_done_callback(lambda _: link.stop())
            try:
                answer = await asyncio.wait_for(reader.read(self.phone, central, consent,
                    enroll=first, revoke=remove), 12)
                if not remove:
                    self.assertEqual(answer[0], 'Lab 9')
                    self.assertEqual(self.phone.pinned(), self.board.digest)
                    self.assertEqual(self.board.pinned(), self.phone.digest)
            finally:
                pipe.stop()
                results = await asyncio.gather(job, return_exceptions=True)
                if isinstance(results[0], Exception) and not isinstance(
                        results[0], (SSL.ZeroReturnError, ConnectionError)):
                    raise results[0]
        self.assertIsNone(self.phone.pinned())
        self.assertIsNone(self.board.pinned())

    async def test_bench_clip_both_formats_and_reconnect(self):
        import hashlib
        from bench import pi_wave, uno_wave
        from test_bench import pi_frame, uno_frame
        from session import Reader
        for first, clip in [(True, uno_wave(uno_frame())), (False, pi_wave(pi_frame()))]:
            radio = bluez.Link()
            client = SimulatedGatt(radio)
            link = reader.Link()
            await link.attach(client)
            shown = []
            async def approve():
                return first and shown == [(self.board.digest, self.phone.digest)]
            job = asyncio.create_task(bluez.one_session(
                radio, self.board, 'LX Pi', time.monotonic()+90,
                lambda a,b: shown.append((a,b)), approve, clip=clip))
            job.add_done_callback(lambda _: link.stop())
            tls = reader.Channel(self.phone, link, enrollment=first, limit=link.fragment)
            try:
                await tls.handshake()
                self.assertEqual(tls.peer, self.board.digest)
                if first:
                    self.phone.enroll(tls.peer)
                api = Reader(tls)
                await api.open()
                self.assertEqual((api.grants, bool(shown)), (1, first))
                page = await api.ask(8, api.generation, 0, 1)
                item, = await api.ask(1, api.generation, 0)
                self.assertEqual(page[3], [item])
                self.assertEqual(item[3:7], [96044, hashlib.sha256(clip).digest(), 'PC audio', 2])
                out = bytearray()
                while len(out) < len(clip):
                    at, chunk = await api.ask(2, *item[:3], len(out), api.limit)
                    self.assertEqual(at, len(out))
                    self.assertTrue(chunk)
                    out.extend(chunk)
                self.assertEqual(out, clip)
                await api.ask(3)
                await tls.close()
            finally:
                radio.stop()
                await asyncio.gather(job, return_exceptions=True)

    async def test_one_file_reconnect_revoke(self):
        await self.session(True)
        self.assertEqual(self.phone.pinned(),self.board.digest)
        self.assertEqual(self.board.pinned(),self.phone.digest)
        await self.session(False)
        await self.session(False,revoke=True)
        self.assertIsNone(self.phone.pinned())
        self.assertIsNone(self.board.pinned())

    async def test_independent_approvals(self):
        with self.assertRaises(PermissionError):
            await self.session(True,approve_app=False)
        self.assertIsNone(self.phone.pinned())
        self.assertIsNone(self.board.pinned())
        with self.assertRaises((OSError,SSL.Error)):
            await self.session(True,approve_device=False)
        self.assertIsNone(self.board.pinned())

    async def test_shape_single_owner_and_indication_backpressure(self):
        link=bluez.Link()
        sim=SimulatedGatt(link)
        self.assertEqual(sim.ad.ServiceUUIDs,[SERVICE])
        self.assertEqual(sim.tx.Flags,['indicate'])
        self.assertEqual(sim.boot.Flags,['read'])
        self.assertEqual(sim.rx.Flags,['write'])
        self.assertIn('Confirm',[m.name for m in sim.tx.introspect().methods])
        with self.assertRaises(DBusError):link.accept(sim.device,b'x','request',0)
        link.hello(sim.device)
        link.subscribe()
        for args in [('other',b'y','request',0),(sim.device,b'x','command',0),
                     (sim.device,b'x','request',2),(sim.device,b'x'*513,'request',0)]:
            with self.assertRaises(DBusError):link.accept(*args)
        with self.assertRaises(DBusError):link.subscribe()
        with self.assertRaises(DBusError):link.hello('other')
        link.notify=lambda data:None
        first=asyncio.create_task(link.send(b'x'))
        await asyncio.sleep(0)
        self.assertFalse(first.done())
        with self.assertRaises(ConnectionError):await link.send(b'y')
        invoke(sim.tx,'Confirm')
        await first
        link.stop()

    async def test_local_state_cannot_be_silently_overwritten(self):
        self.board.enroll(self.phone.digest)
        with self.assertRaises(FileExistsError):self.board.enroll(self.phone.digest)
        self.board.grant.chmod(0o644)
        with self.assertRaises(PermissionError):self.board.pinned()


if __name__=='__main__':
    unittest.main()
