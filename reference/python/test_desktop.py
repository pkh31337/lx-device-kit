# SPDX-License-Identifier: Apache-2.0
import asyncio
from pathlib import Path
import sys
import tempfile
import time
from types import SimpleNamespace as NS
import unittest
import uuid
from unittest.mock import patch

from lxwire import HELLO, encode, decode
from windows_ble import WinPipe
from pc_audio import pcm, load, validate
from tone import Session, SAMPLE
from tlsio import Channel, Identity
from session import serve

sys.path.insert(0, str(Path(__file__).resolve().parents[2]/'scripts'))
import native


class Setup(unittest.TestCase):
    def test_install_boundary(self):
        for bad in ['COM0', '1', 'COM1 --erase-all', 'COM1\n', 'usb']:
            with self.assertRaises(ValueError):
                native.port_name(bad)
        def test(size='16MB', enabled='Disabled', reply='INSTALL COM7'):
            history = []
            def run(cmd, **kw):
                self.assertTrue(kw['check'])
                history.append(cmd)
                return NS(stdout=(f'Secure Boot: {enabled}\r\nFlash Encryption: Disabled\r\n'
                                  f'Detected flash size: {size}\r\n').encode())
            with patch.object(native, 'idf_command', return_value=['python', 'idf.py']):
                try:
                    native.install('out', 'COM7', ask=lambda _: reply, run=run)
                except ValueError:
                    pass
            return [cmd for cmd in history if 'write_flash' in cmd]
        self.assertFalse(test('8MB'))
        self.assertFalse(test(enabled='Enabled'))
        self.assertFalse(test(reply='INSTALL COM8'))
        self.assertFalse(test(reply=''))
        (cmd,) = test()
        self.assertEqual(cmd[-6::2], ['0x0', '0x8000', '0x10000'])
        self.assertNotIn('--force', cmd)

    def test_wav(self):
        data = pcm(bytes(4*44100), 44100, 2)
        self.assertEqual(len(data), 32044)
        validate(data)
        with tempfile.TemporaryDirectory() as root:
            path = Path(root)/'clip.wav'
            path.write_bytes(data + b'Do not forward extra bytes')
            self.assertEqual(load(path), data)
            path.write_bytes(data[:-6])
            with self.assertRaises(ValueError):
                load(path)
        for bad in [b'', data[:-2], SAMPLE]:
            with self.assertRaises(ValueError):
                Session('PC', lambda: True, clip=bad)
        with self.assertRaises(ValueError):
            pcm(bytes(320002), 16000, 1)

    @unittest.skipUnless(sys.platform=='win32', 'Windows runtime')
    def test_windows(self):
        import winrt.runtime as rt
        import sounddevice
        from winrt.windows.devices.bluetooth import genericattributeprofile as g
        from winrt.windows.storage.streams import DataWriter
        from win_store import WindowsIdentity
        import pc
        with tempfile.TemporaryDirectory() as root:
            device = WindowsIdentity(root)
            device.enroll('01'*32)
            second = WindowsIdentity(root)
            self.assertEqual(device.digest, second.digest)
            self.assertEqual(second.pinned(), '01'*32)
            self.assertNotIn(bytes.fromhex('01'*32), device.pin.read_bytes())
            self.assertTrue(second.forget('01'*32))
            self.assertIsNone(device.pinned())
            device.pin.write_bytes(b'bad')
            with self.assertRaises(Exception):
                device.pinned()
        def properties():
            rt.init_apartment(rt.ApartmentType.MULTI_THREADED)
            try:
                params = g.GattLocalCharacteristicParameters()
                params.characteristic_properties = g.GattCharacteristicProperties.INDICATE
                opt = g.GattServiceProviderAdvertisingParameters()
                opt.is_connectable = opt.is_discoverable = True
                writer = DataWriter()
                writer.write_bytes(HELLO)
                self.assertEqual(bytes(writer.detach_buffer()), HELLO)
            finally:
                rt.uninit_apartment()
        import concurrent.futures as futures
        with futures.ThreadPoolExecutor(1) as worker:
            worker.submit(properties).result()
        for lang in (True,False):
            window = pc.tk.Tk()
            ui = pc.Desktop(window, lang)
            window.update()
            self.assertEqual(ui.accept.cget('state'), 'disabled')
            ui.close()


class Duplex(unittest.IsolatedAsyncioTestCase):
    async def test_gatt(self):
        central = NS(device_id=NS(id='A'))
        client = NS(session=central, max_notification_size=244)
        sent = []
        async def indicate(data, owner):
            self.assertIs(owner, client)
            sent.append(data)
            return NS(status=0)
        tx = NS(subscribed_clients=[], notify_value_async=indicate)
        pipe = WinPipe(tx)
        class Data(bytes):
            length=3
        async def request(read, **values):
            result = []
            req = NS(respond_with_value=result.append, respond_with_protocol_error=result.append,
                     respond=lambda:result.append('written'), **values)
            async def get():
                return req
            await pipe.request(NS(session=central, get_request_async=get), read,
                               NS(complete=lambda:result.append('finished')))
            return result
        self.assertEqual(await request(True,offset=0), [HELLO,'finished'])
        tx.subscribed_clients=[client]
        self.assertIs(pipe.subscribed(),client)
        self.assertEqual(await request(False,offset=2), [8,'finished'])
        self.assertEqual(await request(False,offset=0,option=1), [8,'finished'])
        self.assertEqual(await request(False,offset=0,option=0,value=Data(b'abc')), ['written','finished'])
        self.assertEqual(await pipe.receive(), b'abc')
        await pipe.send(b'xyz')
        self.assertEqual(sent,[b'xyz'])
        tx.subscribed_clients.append(client)
        self.assertIsNone(pipe.subscribed())
        with self.assertRaises(ConnectionError):
            await pipe.send(b'xyz')

    async def test_end_to_end(self):
        with tempfile.TemporaryDirectory() as root:
            def identity(where,server):
                if sys.platform=='win32':
                    from win_store import WindowsIdentity
                    obj=WindowsIdentity(Path(root)/where)
                    obj.server=server
                    return obj
                return Identity(Path(root)/where,server=server)
            pc,phone=identity('pc', True),identity('phone',False)
            # Use a client certificate when exercising Windows' device-only store.
            if sys.platform=='win32':
                from tlsio import credentials, fingerprint
                phone.cert,phone.key=credentials(False)
                phone.digest=fingerprint(phone.cert)
            class End:
                def __init__(self):
                    self.queue=asyncio.Queue()
                async def send(self, data):
                    await self.peer.queue.put(data)
                async def receive(self):
                    return await self.queue.get()
            for first in (True,False):
                a,b=End(),End()
                a.peer,b.peer=b,a
                clip=pcm(bytes(96000),16000,1) if not first else None
                async def approve():
                    return first
                task=asyncio.create_task(serve(pc,a,'LX PC', time.monotonic()+90,
                                         lambda x,y:None, approve,fragment=244,clip=clip))
                chan=Channel(phone,b,enrollment=first,limit=244)
                await chan.handshake()
                if first:
                    phone.enroll(chan.peer)
                seq=0
                async def ask(code,*args):
                    nonlocal seq
                    seq+=1
                    await chan.send(encode([2,seq,code,*args]))
                    reply=decode(await chan.receive())
                    self.assertEqual(reply[:4],[2,seq,code,0])
                    return reply[4:]
                view=await ask(0)
                self.assertEqual(view[1:4],[1,0,1])
                page=await ask(8,view[7],0,1)
                item,=await ask(1,view[7],0)
                self.assertEqual(page[3],[item])
                payload=bytearray()
                while len(payload)<item[3]:
                    at,chunk=await ask(2,*item[:3],len(payload),view[4])
                    self.assertEqual(at,len(payload))
                    payload.extend(chunk)
                self.assertEqual(payload,clip or SAMPLE)
                await ask(3)
                await ask(19)
                await chan.close()
                if not task.done():
                    task.cancel()
                await asyncio.gather(task,return_exceptions=True)
