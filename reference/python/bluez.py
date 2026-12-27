#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""File-only peripheral using BlueZ's D-Bus GATT API, one session per run.
Use a dedicated powered Linux BLE adapter capable of peripheral advertising.
Only the published synthetic file is visible. Does not enable the adapter or
change OS pairing/trust. These D-Bus exports are not a generic serial tunnel.
"""
import argparse
import asyncio
from pathlib import Path
import re
import sys
import time

from dbus_next import BusType, DBusError, Variant
from dbus_next.aio import MessageBus
from dbus_next.constants import PropertyAccess
from dbus_next.service import ServiceInterface, dbus_property, method
from OpenSSL import SSL

from lxwire import BOOT, HELLO, RX, SERVICE, TX, label
from session import pins, serve
from tlsio import Identity

APP='/org/lx/kit'
SVC=APP+'/service0'
AD='/org/lx/advertisement'
READ=PropertyAccess.READ


def decline():
    raise DBusError('org.bluez.Error.NotPermitted', 'One acknowledged kit session only')


async def prompt_yes():
    """Wait without blocking BlueZ or retaining stdin when the session is cancelled."""
    loop=asyncio.get_running_loop()
    choice=loop.create_future()

    def request():
        if not choice.done():
            choice.set_result(sys.stdin.readline().strip()=='YES')
    print('Only if both fingerprints match and the phone approved, type YES within 50 s.',flush=True)
    loop.add_reader(sys.stdin.fileno(),request)
    try:
        return await choice
    finally:
        loop.remove_reader(sys.stdin.fileno())


class Link:
    def __init__(self):
        self.queue=asyncio.Queue(maxsize=416)
        self.ready=asyncio.Event()
        self.confirmed=asyncio.Event()
        self.ended=asyncio.Event()
        self.owner=None
        self.pending=False
        self.subscribed=False
        self.notify=None
        self.inflight=0

    def hello(self, device):
        if not device or self.ended.is_set() or self.owner not in (None,device):
            decline()
        self.owner=device
        return HELLO

    def subscribe(self):
        if self.subscribed or self.ended.is_set():
            decline()
        self.subscribed=True

    def accept(self, device, data, kind, offset):
        if (self.ended.is_set() or not self.subscribed or not device or self.owner!=device
                or not 1<=len(data)<=512 or kind!='request' or offset!=0):
            decline()
        if self.queue.full() or self.inflight+len(data)>8192:
            self.stop()
            decline()
        self.queue.put_nowait(bytes(data))
        self.inflight+=len(data)
        self.ready.set()

    async def receive(self):
        if self.ended.is_set():
            raise ConnectionError('closed')
        data=await self.queue.get()
        self.inflight-=len(data)
        return data

    async def send(self, data):
        if self.pending or not self.subscribed or self.ended.is_set():
            raise ConnectionError('not subscribed')
        self.confirmed.clear()
        self.pending=True
        try:
            self.notify(data)
            await asyncio.wait_for(self.confirmed.wait(),9)
            if self.ended.is_set():
                raise ConnectionError('closed')
        finally:
            self.pending=False

    def ack(self):
        if self.pending:
            self.confirmed.set()

    def stop(self):
        self.ended.set()
        self.confirmed.set()
        self.ready.set()
        if not self.queue.full():
            self.queue.put_nowait(b'')
        self.subscribed=False


class Advertisement(ServiceInterface):
    def __init__(self, link):
        super().__init__('org.bluez.LEAdvertisement1')
        self.link=link

    @method()
    def Release(self):
        self.link.stop()

    @dbus_property(access=READ)
    def Type(self) -> 's':
        return 'peripheral'

    @dbus_property(access=READ)
    def ServiceUUIDs(self) -> 'as':
        return [SERVICE]

    @dbus_property(access=READ)
    def LocalName(self) -> 's':
        return 'LX Kit'


class Service(ServiceInterface):
    def __init__(self):
        super().__init__('org.bluez.GattService1')

    @dbus_property(access=READ)
    def UUID(self) -> 's':
        return SERVICE

    @dbus_property(access=READ)
    def Primary(self) -> 'b':
        return True


class Characteristic(ServiceInterface):
    def __init__(self, link, uuid, flag):
        super().__init__('org.bluez.GattCharacteristic1')
        self.link,self.uuid,self.flag=link,uuid,flag

    @dbus_property(access=READ)
    def UUID(self) -> 's':
        return self.uuid

    @dbus_property(access=READ)
    def Service(self) -> 'o':
        return SVC

    @dbus_property(access=READ)
    def Flags(self) -> 'as':
        return [self.flag]


class Bootstrap(Characteristic):
    @method()
    def ReadValue(self, options: 'a{sv}') -> 'ay':
        if 'device' not in options or ('offset' in options and options['offset'].value!=0):
            decline()
        return self.link.hello(options['device'].value)


class Input(Characteristic):
    @method()
    def WriteValue(self, value: 'ay', options: 'a{sv}'):
        if 'device' not in options or options.get('prepare-authorize',Variant('b',False)).value:
            decline()
        self.link.accept(options['device'].value, value, options.get('type',Variant('s','request')).value,
                         options.get('offset',Variant('q',0)).value)


class Output(Characteristic):
    def __init__(self, link):
        super().__init__(link, TX, 'indicate')
        self.value=b''
        self.link.notify=self.publish

    @dbus_property(access=READ)
    def Value(self) -> 'ay':
        return self.value

    @dbus_property(access=READ)
    def Notifying(self) -> 'b':
        return self.link.subscribed

    def publish(self, value):
        self.value=bytes(value)
        self.emit_properties_changed({'Value':self.value})

    @method()
    def StartNotify(self):
        self.link.subscribe()
        self.emit_properties_changed({'Notifying':True})

    @method()
    def StopNotify(self):
        self.link.stop()
        self.value=b''
        self.emit_properties_changed({'Notifying':False})

    @method()
    def Confirm(self):
        self.link.ack()


def exports(link):
    return {SVC:Service(), SVC+'/char0':Bootstrap(link,BOOT,'read'),
            SVC+'/char1':Input(link,RX,'write'), SVC+'/char2':Output(link), AD:Advertisement(link)}


async def one_session(link, identity, name, deadline, show=pins, approve=prompt_yes, *, recorder=False, clip=None, studio=None):
    async def work():
        await asyncio.wait_for(link.ready.wait(), 90)
        if not link.ended.is_set():
            await serve(identity,link,name,deadline,show,approve,recorder=recorder,clip=clip, studio=studio)
    job=asyncio.create_task(work())
    closed=asyncio.create_task(link.ended.wait())
    try:
        ready,_=await asyncio.wait([job,closed],return_when=asyncio.FIRST_COMPLETED)
        if job in ready:
            await job
    finally:
        link.stop()
        for task in (job,closed):
            task.cancel()
        await asyncio.gather(job,closed,return_exceptions=True)


async def main(args, *, clip=None, studio=None, confirm=prompt_yes):
    if clip is not None:
        from pc_audio import validate
        validate(clip)
        if args.recorder or args.forget:
            raise ValueError("Choose a file-only session")
    if not re.fullmatch(r'hci[0-9]+',args.adapter):
        raise ValueError('specify a dedicated adapter such as hci1')
    identity=Identity(args.home,server=True)
    if args.forget:
        peer=identity.pinned()
        if peer and input('Remove this single local grant? Type FORGET: ')=='FORGET':
            identity.forget(peer)
            print('Local grant removed. Remove the old entry on the phone too.')
        return
    if args.pair!=(identity.pinned() is None):
        raise ValueError('use --pair only for an unregistered provider')
    if args.pair and not sys.stdin.isatty():
        raise ValueError('a local terminal is required to enroll')
    name=label(args.name)
    bus=await MessageBus(bus_type=BusType.SYSTEM).connect()
    path='/org/bluez/'+args.adapter
    link=Link()
    gatt=adv=None
    registered=advertising=False
    try:
        obj=bus.get_proxy_object('org.bluez',path,await bus.introspect('org.bluez',path))
        props=obj.get_interface('org.freedesktop.DBus.Properties')
        if not (await props.call_get('org.bluez.Adapter1','Powered')).value:
            raise ValueError('adapter is off')
        gatt=obj.get_interface('org.bluez.GattManager1')
        adv=obj.get_interface('org.bluez.LEAdvertisingManager1')
        for key,value in exports(link).items():
            bus.export(key,value)
        await gatt.call_register_application(APP,{})
        registered=True
        await adv.call_register_advertisement(AD,{})
        advertising=True
        print('Advertising LX Kit.', 'Voice recorder.' if studio else 'One synthetic file.' if clip is None else 'One microphone clip.',
              'Ctrl-C stops the session.',flush=True)
        deadline=time.monotonic()+90
        if args.pair:
            print('Pairing window open for 90 s.',flush=True)
        await asyncio.wait_for(one_session(link,identity,name,deadline,approve=confirm, recorder=args.recorder,clip=clip, studio=studio),
                               None if studio else (360 if clip is not None else 180))
    finally:
        link.stop()
        if advertising:
            try:
                await adv.call_unregister_advertisement(AD)
            except DBusError:
                pass
        if registered:
            try:
                await gatt.call_unregister_application(APP)
            except DBusError:
                pass
        bus.disconnect()


if __name__=='__main__':
    ap=argparse.ArgumentParser(description=__doc__)
    ap.add_argument('--adapter',required=True)
    ap.add_argument('--home',required=True,type=Path)
    ap.add_argument('--name',default='My Linux Board')
    ap.add_argument('--recorder',action='store_true',help='Report the same sample as a read-only original')
    mode=ap.add_mutually_exclusive_group()
    mode.add_argument('--pair',action='store_true')
    mode.add_argument('--forget',action='store_true')
    try:
        asyncio.run(main(ap.parse_args()))
    except (KeyboardInterrupt, SSL.ZeroReturnError):
        pass
    except (OSError,ValueError,DBusError,SSL.Error,TimeoutError) as failure:
        raise SystemExit('Stopped. Check local approval, adapter and kit version. '+type(failure).__name__)
