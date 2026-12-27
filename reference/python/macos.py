#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Run a one-file LX peripheral on a Mac with Core Bluetooth and PyObjC.
Use a second device as the reader. No microphone, user files or system bonds.
"""
import argparse
import asyncio
from pathlib import Path
import sys
import time

import CoreBluetooth as cb
from Foundation import NSDate, NSDefaultRunLoopMode, NSObject, NSRunLoop
from OpenSSL import SSL
import objc

from apple_pipe import Pipe
from lxwire import BOOT, RX, SERVICE, TX, label
from session import pins, serve
from tlsio import Identity


def same(ch, uuid):
    return ch is not None and str(ch.UUID().UUIDString()).lower() == uuid.lower()


def make(uuid, flags, permissions):
    return cb.CBMutableCharacteristic.alloc().initWithType_properties_value_permissions_(
        cb.CBUUID.UUIDWithString_(uuid), flags, None, permissions)


class LXDelegate(NSObject, protocols=[objc.protocolNamed("CBPeripheralManagerDelegate")]):
    def peripheralManagerDidUpdateState_(self, manager):
        state = manager.state()
        if state != cb.CBManagerStatePoweredOn:
            if state != cb.CBManagerStateUnknown or self.service is not None:
                self.pipe.stop()
            return
        if self.service is not None or self.pipe.ended.is_set():
            return
        self.tx = make(TX, cb.CBCharacteristicPropertyIndicate, 0)
        self.service = cb.CBMutableService.alloc().initWithType_primary_(
            cb.CBUUID.UUIDWithString_(SERVICE), True)
        self.service.setCharacteristics_([
            make(BOOT, cb.CBCharacteristicPropertyRead, cb.CBAttributePermissionsReadable),
            make(RX, cb.CBCharacteristicPropertyWrite, cb.CBAttributePermissionsWriteable),
            self.tx])
        manager.addService_(self.service)

    def peripheralManager_didAddService_error_(self, manager, service, error):
        if error is not None or self.pipe.ended.is_set() or not same(service, SERVICE):
            self.pipe.stop()
            return
        manager.startAdvertising_({
            cb.CBAdvertisementDataServiceUUIDsKey: [service.UUID()],
            cb.CBAdvertisementDataLocalNameKey: 'LX Kit'})

    def peripheralManagerDidStartAdvertising_error_(self, manager, error):
        if error is not None:
            self.pipe.stop()
        else:
            self.advertising.set()

    def peripheralManager_didReceiveReadRequest_(self, manager, request):
        result = cb.CBATTErrorReadNotPermitted
        if same(request.characteristic(), BOOT):
            if request.offset():
                result = cb.CBATTErrorInvalidOffset
            else:
                try:
                    request.setValue_(self.pipe.bootstrap(request.central().identifier()))
                    result = cb.CBATTErrorSuccess
                except PermissionError:
                    pass
        manager.respondToRequest_withResult_(request, result)

    def peripheralManager_central_didSubscribeToCharacteristic_(self, manager, central, ch):
        if same(ch, TX) and self.pipe.subscribe(central.identifier(), central.maximumUpdateValueLength()):
            self.central = central
            manager.stopAdvertising()

    def peripheralManager_central_didUnsubscribeFromCharacteristic_(self, manager, central, ch):
        if same(ch, TX):
            self.pipe.unsubscribe(central.identifier())

    def peripheralManager_didReceiveWriteRequests_(self, manager, requests):
        if not requests:
            return
        req = requests[0]
        # One application fragment per acknowledged write. Reject a whole
        # prepared group without accepting even the first fragment.
        result = cb.CBATTErrorWriteNotPermitted
        if len(requests) == 1 and same(req.characteristic(), RX):
            if req.offset():
                result = cb.CBATTErrorInvalidOffset
            else:
                try:
                    self.pipe.accept(req.central().identifier(), bytes(req.value() or b''))
                    result = cb.CBATTErrorSuccess
                except PermissionError:
                    pass
                except BufferError:
                    result = cb.CBATTErrorInsufficientResources
        manager.respondToRequest_withResult_(req, result)

    def peripheralManagerIsReadyToUpdateSubscribers_(self, manager):
        self.pipe.writable.set()


async def approve():
    loop = asyncio.get_running_loop()
    choice = loop.create_future()

    def read():
        if not choice.done():
            choice.set_result(sys.stdin.readline().strip() == 'YES')
    print('After matching both fingerprints and approving on the phone, type YES within 50 s.', flush=True)
    loop.add_reader(sys.stdin.fileno(), read)
    try:
        return await choice
    finally:
        loop.remove_reader(sys.stdin.fileno())


async def runloop():
    loop = NSRunLoop.currentRunLoop()
    while True:
        with objc.autorelease_pool():
            for _ in range(16):
                if not loop.runMode_beforeDate_(NSDefaultRunLoopMode, NSDate.date()):
                    break
        await asyncio.sleep(0.004)


async def connect(delegate, identity, name, show, confirm, recorder, clip=None, studio=None):
    await asyncio.wait_for(delegate.advertising.wait(), 10)
    print('LX Voice ready' if studio else 'Advertising LX Kit. One read-only file. Ctrl-C stops this session.', flush=True)
    deadline = time.monotonic() + 90
    if identity.pinned() is None:
        print('Pairing window open for 90 s.', flush=True)
    pipe = delegate.pipe
    await asyncio.wait_for(pipe.ready.wait(), 90)
    if pipe.ended.is_set():
        raise ConnectionError('closed')
    await serve(identity, pipe, name, deadline, show, confirm, fragment=pipe.limit, recorder=recorder, clip=clip, studio=studio)
    # Core Bluetooth has no callback for each indication. Keep the service
    # alive for CLOSE until the central unsubscribes or the drain period ends.
    try:
        await asyncio.wait_for(pipe.ended.wait(), 2)
    except TimeoutError:
        pass


async def peripheral(identity, name, show=pins, confirm=approve, *, recorder=False, clip=None, studio=None):
    delegate = LXDelegate.alloc().init()
    delegate.service = delegate.central = delegate.tx = None
    delegate.advertising = asyncio.Event()

    def indicate(data):
        return manager.updateValue_forCharacteristic_onSubscribedCentrals_(
            data, delegate.tx, [delegate.central])

    delegate.pipe = Pipe(indicate)
    manager = cb.CBPeripheralManager.alloc().initWithDelegate_queue_options_(
        delegate, None, {cb.CBPeripheralManagerOptionShowPowerAlertKey: False})
    task = asyncio.create_task(connect(delegate, identity, name, show, confirm, recorder, clip, studio))
    closed = asyncio.create_task(delegate.pipe.ended.wait())
    pumping = asyncio.create_task(runloop())
    try:
        done, _ = await asyncio.wait([pumping, task, closed],
                                     return_when=asyncio.FIRST_COMPLETED, timeout=None if studio is not None else 180)
        if not done:
            raise TimeoutError('session expired')
        if pumping in done:
            await pumping
        if task in done:
            await task
        elif not delegate.advertising.is_set():
            raise ConnectionError('peripheral unavailable')
    finally:
        delegate.pipe.stop()
        if manager.state() == cb.CBManagerStatePoweredOn:
            manager.stopAdvertising()
            manager.removeAllServices()
        manager.setDelegate_(None)
        for job in (pumping, task, closed):
            job.cancel()
        await asyncio.gather(pumping, task, closed, return_exceptions=True)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--home', required=True, type=Path)
    parser.add_argument('--name', default='My Mac')
    parser.add_argument('--recorder', action='store_true', help='Report the same sample as a read-only original')
    mode = parser.add_mutually_exclusive_group()
    mode.add_argument('--pair', action='store_true')
    mode.add_argument('--forget', action='store_true')
    args = parser.parse_args()
    identity = Identity(args.home, server=True)
    if args.forget:
        peer = identity.pinned()
        if peer and input('Remove this single local grant? Type FORGET: ') == 'FORGET':
            identity.forget(peer)
            print('Local grant removed. Remove the old entry on the phone too.')
        return
    if args.pair != (identity.pinned() is None):
        parser.error('use --pair only for an unregistered provider')
    if args.pair and not sys.stdin.isatty():
        parser.error('use an interactive terminal to approve pairing')
    asyncio.run(peripheral(identity, label(args.name), recorder=args.recorder))


if __name__ == '__main__':
    try:
        main()
    except (KeyboardInterrupt, SSL.ZeroReturnError):
        pass
    except (OSError, ValueError, SSL.Error, TimeoutError) as error:
        raise SystemExit('Stopped. Check Bluetooth, local approval and kit version. ' + type(error).__name__)
