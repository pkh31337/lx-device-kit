# SPDX-License-Identifier: Apache-2.0
"""PyObjC request handling checks. No manager is created and no radio is opened."""
from types import SimpleNamespace
import unittest

from macos import BOOT, RX, TX, LXDelegate, Pipe, cb, make
from lxwire import HELLO


class Request:
    def __init__(self, ch, owner='first', value=b'abc', offset=0):
        self.ch, self.owner = ch, owner
        self.raw, self.position = value, offset

    def characteristic(self):
        return self.ch

    def central(self):
        return SimpleNamespace(identifier=lambda: self.owner, maximumUpdateValueLength=lambda: 182)

    def value(self):
        return self.raw

    def setValue_(self, value):
        self.raw = value

    def offset(self):
        return self.position


class DelegateTest(unittest.TestCase):
    def setUp(self):
        self.board = LXDelegate.alloc().init()
        self.board.pipe = Pipe(lambda _: True)
        self.boot = make(BOOT, cb.CBCharacteristicPropertyRead, cb.CBAttributePermissionsReadable)
        self.input = make(RX, cb.CBCharacteristicPropertyWrite, cb.CBAttributePermissionsWriteable)
        self.output = make(TX, cb.CBCharacteristicPropertyIndicate, 0)
        self.replies = []
        self.paused = False
        self.request = Request(self.boot)
        self.board.peripheralManager_didReceiveReadRequest_(self, self.request)
        self.assertEqual(self.request.raw, HELLO)
        self.assertEqual(self.replies, [(self.request, cb.CBATTErrorSuccess)])
        self.board.peripheralManager_central_didSubscribeToCharacteristic_(
            self, self.request.central(), self.output)
        self.assertTrue(self.paused)
        self.assertEqual(self.board.pipe.limit, 182)

    def stopAdvertising(self):
        self.paused = True

    def respondToRequest_withResult_(self, request, status):
        self.replies.append((request, status))

    def test_read_and_write_responses(self):
        for req, error in [
            (Request(self.boot, offset=1), cb.CBATTErrorInvalidOffset),
            (Request(self.boot, 'other'), cb.CBATTErrorReadNotPermitted),
            (Request(self.output), cb.CBATTErrorReadNotPermitted),
        ]:
            self.replies.clear()
            self.board.peripheralManager_didReceiveReadRequest_(self, req)
            self.assertEqual(self.replies, [(req, error)])
        request = Request(self.input)
        for batch, error in [
            ([request, request], cb.CBATTErrorWriteNotPermitted),
            ([Request(self.input, offset=1)], cb.CBATTErrorInvalidOffset),
            ([Request(self.input, 'other')], cb.CBATTErrorWriteNotPermitted),
            ([Request(self.input, value=b'')], cb.CBATTErrorWriteNotPermitted),
            ([Request(self.boot)], cb.CBATTErrorWriteNotPermitted),
            ([request], cb.CBATTErrorSuccess),
        ]:
            self.replies.clear()
            self.board.peripheralManager_didReceiveWriteRequests_(self, batch)
            self.assertEqual(self.replies, [(batch[0], error)])
        self.assertEqual(self.board.pipe.buffered, 3)

    def test_indications_for_only_the_subscriber(self):
        other = Request(self.output, 'other').central()
        self.board.peripheralManager_central_didSubscribeToCharacteristic_(self, other, self.output)
        self.assertEqual(self.board.central.identifier(), 'first')
        self.board.peripheralManager_central_didUnsubscribeFromCharacteristic_(self, other, self.output)
        self.assertFalse(self.board.pipe.ended.is_set())
        self.board.peripheralManagerIsReadyToUpdateSubscribers_(self)
        self.assertTrue(self.board.pipe.writable.is_set())
        self.board.peripheralManager_central_didUnsubscribeFromCharacteristic_(
            self, self.request.central(), self.output)
        self.assertTrue(self.board.pipe.ended.is_set())
