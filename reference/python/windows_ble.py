# SPDX-License-Identifier: Apache-2.0
"""Windows GATT peripheral. Deferrals are completed on one asyncio loop."""
import asyncio
from contextlib import suppress
import time
from uuid import UUID

from apple_pipe import Pipe
from lxwire import SERVICE, BOOT, RX, TX
from session import serve


def central(session):
    return session.device_id.id


class WinPipe(Pipe):
    def __init__(self, tx):
        super().__init__(None)
        self.tx = tx
        self.lock = asyncio.Lock()

    def subscribed(self):
        clients = list(self.tx.subscribed_clients)
        if len(clients) != 1 or central(clients[0].session) != self.owner:
            if self.limit or clients:
                self.stop()
            return None
        client = clients[0]
        size = min(512, client.max_notification_size)
        if not self.limit and not self.subscribe(self.owner, size):
            self.stop()
            return None
        return client

    async def send(self, data):
        client = self.subscribed()
        if self.sending or not client or not 1 <= len(data) <= self.limit:
            raise ConnectionError('No sole subscriber')
        self.sending = True
        try:
            result = await self.tx.notify_value_async(data, client)
            if not result or result.status != 0 or self.ended.is_set():
                raise ConnectionError('Indication failed')
        except BaseException:
            self.stop()
            raise
        finally:
            self.sending = False

    async def request(self, args, reading, deferred):
        try:
            async with self.lock:
                req = await args.get_request_async()
                if req is None:
                    self.stop()
                    return
                peer = central(args.session)
                try:
                    if req.offset != 0:
                        raise PermissionError()
                    if reading:
                        req.respond_with_value(self.bootstrap(peer))
                    else:
                        if req.option != 0 or not self.subscribed() or not 1 <= req.value.length <= 512:
                            raise PermissionError()
                        self.accept(peer, bytes(req.value))
                        req.respond()
                except (PermissionError, BufferError):
                    req.respond_with_protocol_error(0x08)
        except Exception:
            self.stop()
        finally:
            deferred.complete()


async def peripheral(identity, name, show, approve, *, clip=None, studio=None, ready=lambda: None):
    from winrt.windows.devices.bluetooth import BluetoothAdapter
    from winrt.windows.devices.bluetooth import genericattributeprofile as g
    adapter = await BluetoothAdapter.get_default_async()
    if not adapter or not adapter.is_peripheral_role_supported:
        raise NotImplementedError('Bluetooth peripheral unavailable')
    result = await g.GattServiceProvider.create_async(UUID(SERVICE))
    if result.error != 0 or not result.service_provider:
        raise ConnectionError('GATT provider not available')
    provider = result.service_provider
    async def make(uuid, prop):
        params = g.GattLocalCharacteristicParameters()
        params.characteristic_properties = prop
        answer = await provider.service.create_characteristic_async(UUID(uuid), params)
        if answer.error != 0 or not answer.characteristic:
            raise ConnectionError('Characteristic unavailable')
        return answer.characteristic
    props = g.GattCharacteristicProperties
    boot = await make(BOOT, props.READ)
    rx = await make(RX, props.WRITE)
    tx = await make(TX, props.INDICATE)
    pipe = WinPipe(tx)
    loop = asyncio.get_running_loop()
    handlers = []
    tasks = set()

    def attach(obj, event, callback):
        token = getattr(obj, 'add_' + event)(callback)
        handlers.append((getattr(obj, 'remove_' + event), token))

    def schedule(args, reading, deferred):
        if pipe.ended.is_set():
            deferred.complete()
            return
        task = loop.create_task(pipe.request(args, reading, deferred))
        tasks.add(task)
        task.add_done_callback(tasks.discard)

    def receive(args, reading):
        deferred = args.get_deferral()
        try:
            loop.call_soon_threadsafe(schedule, args, reading, deferred)
        except RuntimeError:
            deferred.complete()

    async def interact():
        deadline = time.monotonic() + 90
        ready()
        await asyncio.wait_for(pipe.ready.wait(), 90)
        if pipe.ended.is_set():
            raise ConnectionError('Disconnected')
        await serve(identity, pipe, name, deadline, show, approve, fragment=pipe.limit, clip=clip, studio=studio)

    try:
        attach(boot, 'read_requested', lambda _, a: receive(a, True))
        attach(rx, 'write_requested', lambda _, a: receive(a, False))
        attach(tx, 'subscribed_clients_changed', lambda *_: loop.call_soon_threadsafe(pipe.subscribed))
        options = g.GattServiceProviderAdvertisingParameters()
        options.is_connectable = options.is_discoverable = True
        provider.start_advertising(options)
        states = g.GattServiceProviderAdvertisementStatus
        async with asyncio.timeout(10):
            while provider.advertisement_status != states.STARTED:
                if provider.advertisement_status in (states.ABORTED, states.STARTED_WITHOUT_ALL_ADVERTISEMENT_DATA):
                    raise ConnectionError('Could not advertise full service UUID')
                await asyncio.sleep(.1)
        job = asyncio.create_task(interact())
        end = asyncio.create_task(pipe.ended.wait())
        try:
            done, _ = await asyncio.wait([job, end], timeout=None if studio is not None else 300, return_when=asyncio.FIRST_COMPLETED)
            if job in done:
                await job
            elif not done:
                raise TimeoutError()
        finally:
            end.cancel()
            job.cancel()
            await asyncio.gather(job, end, return_exceptions=True)
    finally:
        pipe.stop()
        for remove, token in reversed(handlers):
            with suppress(Exception):
                remove(token)
        with suppress(Exception):
            provider.stop_advertising()
        if tasks:
            await asyncio.gather(*tasks, return_exceptions=True)
