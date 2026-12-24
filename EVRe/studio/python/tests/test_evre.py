# SPDX-License-Identifier: Apache-2.0
"""The evre package (unittest): frames, the map, a device - evre-sim serving the example map - a fast stream's
recording (one made here, and one `evre record` writes from evre_fake_fast), and EVRe Studio's JSON API (a canned
one here; the Studio's own in tests/api_test.py fast).

    python -m unittest discover -s python/tests          (from EVRe Studio's folder)
    EVRE_BUILD=<build folder>: where evre-sim is; without it the device tests are skipped
"""
import json
import math
import os
import shutil
import socket
import struct
import subprocess
import sys
import tempfile
import threading
import types
import time
import unittest
from unittest import mock

HERE = os.path.dirname(os.path.abspath(__file__))
sys.dont_write_bytecode = True  # no __pycache__ beside the sources
sys.path.insert(0, os.path.join(HERE, '..'))
import evre  # noqa: E402
from evre import frame  # noqa: E402

MAP = os.path.join(HERE, '..', '..', 'maps', 'example_device.json')
PORT = 1214


class Frames(unittest.TestCase):
    def test_crc_check_value(self):
        self.assertEqual(evre.crc16(b'123456789'), 0x906E)

    def test_build_and_parse(self):
        request = evre.build(1, frame.READ, 0xD000, 16)
        self.assertEqual(request[:7], bytes([0x7B, 0x01, 0xAA, 0x00, 0xD0, 0x10, 0x00]))
        self.assertEqual(request[-1], 0x7D)
        answer = evre.build(1, frame.READ_RESP, 0xD000, 4, b'\x7b\x7d\x01\x02')
        p = evre.Parser()
        p.feed(b'\x00\x7b junk' + answer[:5])  # garbage, then half a frame
        self.assertIsNone(p.next())
        p.feed(answer[5:])
        got = p.next()
        self.assertEqual((got.fn, got.addr, got.data), (frame.READ_RESP, 0xD000, b'\x7b\x7d\x01\x02'))
        self.assertIsNone(p.next())

    def test_bad_crc_skipped(self):
        good = evre.build(1, frame.WRITE_ACK_RESP, 0x10, 2)
        bad = bytearray(good)
        bad[-2] ^= 0xFF
        p = evre.Parser()
        p.feed(bytes(bad) + good)
        self.assertEqual(p.next().fn, frame.WRITE_ACK_RESP)
        self.assertEqual(p.bad_frames, 1)


class Maps(unittest.TestCase):
    def setUp(self):
        self.map = evre.DeviceMap.load(MAP)

    def test_registers(self):
        with open(MAP, encoding='utf-8') as f:
            self.assertEqual(len(self.map), len(json.load(f)['registers']))
        self.assertEqual(self.map.device_id, 0x1001)
        self.assertEqual(self.map['supply_v'].type, 'f32')  # any case
        self.assertIs(self.map[0xD004], self.map['SUPPLY_V'])

    def test_values(self):
        pressure = self.map['PRESSURE']  # i16, scale 0.01
        self.assertEqual(pressure.encode(1.5), (150).to_bytes(2, 'little'))
        self.assertAlmostEqual(pressure.decode((150).to_bytes(2, 'little')), 1.5)
        led = self.map['LED_MODE']
        self.assertEqual(led.encode('blink'), b'\x02')
        self.assertEqual(led.decoded(b'\x02'), 'blink')
        state = self.map['STATE']
        self.assertEqual(state.decoded((0b0101).to_bytes(2, 'little')), {'MODE': 'run', 'READY': 1, 'ALARM': 0})
        fan = self.map['FAN_SPEED']
        self.assertIn('maximum', fan.limit_problem(150))
        self.assertIsNone(fan.limit_problem(50))
        self.assertEqual(fan.default, 30)
        with self.assertRaises(ValueError):
            fan.encode(300)

    def test_guard_rules(self):
        """what a device with EVRe Guard refuses is not sent: NaN and the infinities, an f32 past the largest float;
        a register that clamps (past_limits) takes a value past its limits; code 15 has its name"""
        setpoint = self.map['SETPOINT']  # f32, -20 .. 120
        for bad in (float('nan'), float('inf'), -float('inf'), 1e39):
            with self.assertRaises(ValueError):
                setpoint.encode(bad)
        self.assertEqual(len(setpoint.encode(3.4e38)), 4)
        self.assertIn('maximum', setpoint.write_problem(struct.pack('<f', 150)))
        clamped = evre.Register({'addr': '0xD000', 'name': 'S', 'type': 'i16', 'access': 'rw', 'min': -100,
                                            'max': 100, 'past_limits': 'clamp'})
        self.assertTrue(clamped.clamps and not setpoint.clamps)
        self.assertIsNone(clamped.write_problem(struct.pack('<h', 150)))
        self.assertIn('maximum', clamped.limit_problem(150))
        self.assertEqual(frame.ERRORS[15], 'value refused')
        # a closed set (its value names, an action's idle value) and the bits no field covers (reserved_zero)
        mode = evre.Register({'addr': '0xD001', 'name': 'CMD', 'type': 'u8', 'access': 'rw', 'write': 'action',
                              'closed': True, 'enum': {'1': 'go', '2': 'stop'}})
        self.assertIsNone(mode.write_problem(b'\x01'))
        self.assertIsNone(mode.write_problem(b'\x00'))  # idle: its default, else 0
        self.assertIn('closed set', mode.write_problem(b'\x03'))
        bits = evre.Register({'addr': '0xD002', 'name': 'CTRL', 'type': 'u8', 'access': 'rw', 'reserved_zero': True,
                              'fields': [{'name': 'MODE', 'bits': '1:0'}]})
        self.assertIsNone(bits.write_problem(b'\x03'))
        self.assertIn('bits', bits.write_problem(b'\x04'))

    def test_overlay(self):
        with tempfile.TemporaryDirectory() as tmp:
            # the base beside the overlay, extended by a relative path (no relative path joins two drives)
            shutil.copy(MAP, tmp)
            overlay = os.path.join(tmp, 'overlay.json')
            with open(overlay, 'w', encoding='utf-8') as f:
                json.dump({'extends': os.path.basename(MAP), 'device': 'Variant', 'registers': [
                    {'addr': '0xD084', 'max': 80, 'unit': None}, {'addr': '0xD012', 'remove': True},
                    {'addr': '0xD200', 'name': 'NEW', 'type': 'u8'}]}, f)
            m = evre.DeviceMap.load(overlay)
            self.assertEqual(m.device, 'Variant')
            self.assertEqual(m['FAN_SPEED'].max, 80)
            self.assertEqual(m['FAN_SPEED'].unit, '')
            self.assertRaises(KeyError, lambda: m['COUNTER'])
            self.assertEqual(m['NEW'].addr, 0xD200)


class _NoLink:
    """a link that is never used: a bus file read without a device"""
    name = 'none'

    def send(self, data):
        raise AssertionError('nothing should be sent')

    def close(self):
        pass


class BusFiles(unittest.TestCase):
    """a bus file as the Bus reads it, without a device"""

    def bus(self, devices):
        with tempfile.TemporaryDirectory() as tmp:
            path = os.path.join(tmp, 'bus.json')
            with open(path, 'w', encoding='utf-8') as fh:
                json.dump({'format': 'evre-bus/1', 'devices': devices}, fh)
            return evre.Bus(_NoLink(), path)

    def test_slave_defaults_to_1(self):
        bus = self.bus([{'name': 'D1', 'map': os.path.abspath(MAP)}])  # as EVRe Studio reads it
        self.assertEqual(bus['D1'].master.slave, 1)
        with self.assertRaises(evre.EvreError):  # two devices at 1
            self.bus([{'name': 'D1', 'map': os.path.abspath(MAP)}, {'name': 'D2', 'map': os.path.abspath(MAP)}])
        with self.assertRaises(evre.EvreError):  # the broadcast address
            self.bus([{'name': 'D1', 'slave': 0, 'map': os.path.abspath(MAP)}])
        with self.assertRaises(evre.EvreError):  # no map
            self.bus([{'name': 'D1', 'slave': 1}])

    def test_broadcast_part_of_a_number(self):
        """a device with EVRe Guard refuses part of a number: a broadcast of one is never sent"""
        bus = self.bus([{'name': 'D1', 'slave': 1, 'map': os.path.abspath(MAP)}])
        self.assertIsNone(bus.broadcast_refusal(0xD080, 4))   # SETPOINT, f32, whole
        self.assertIn('only part of SETPOINT', bus.broadcast_refusal(0xD080, 2))
        self.assertIn('only part of SETPOINT', bus.broadcast_refusal(0xD082, 3))

    def test_empty_bus(self):
        bus = self.bus([])
        self.assertIsInstance(bus.broadcast_refusal(0xD084, 1), str)
        with self.assertRaises(evre.EvreError):
            bus.broadcast('FAN_SPEED', 0)

    def test_constants(self):
        self.assertEqual((frame.BROADCAST, frame.DEVICE_ID, frame.CONFIG), (0, 0xA000, 0xA004))
        self.assertEqual((frame.CAP_AUTO_SEND, frame.CONFIG_AUTO_SEND, frame.AUTO_SEND_BASE_HZ), (0x0800, 0x0008, 8000))


class _CannedLink:
    """a link whose device says only what it is given: the bytes a master receives, piece by piece"""
    name = 'canned'

    def __init__(self, *pieces):
        self.pieces = list(pieces)

    def send(self, data):
        pass

    def receive(self, timeout):
        return self.pieces.pop(0) if self.pieces else b''

    def close(self):
        pass


class _Port:
    """pyserial's Serial as far as SerialLink uses it, counting what would reconfigure a port"""

    def __init__(self, port, baud, timeout):
        self.opened_with, self.changes, self.in_waiting, self.bytes = timeout, 0, 0, b''

    def __setattr__(self, name, value):
        if name == 'timeout':
            self.changes += 1
        object.__setattr__(self, name, value)

    def write(self, data):
        pass

    def read(self, size):
        data, self.bytes = self.bytes[:size], self.bytes[size:]
        return data


class SerialPort(unittest.TestCase):
    """on Windows setting a port's timeout reconfigures it, and an answer arriving meanwhile is lost"""

    def test_the_timeout_is_set_at_opening_only(self):
        fake = types.ModuleType('serial')
        fake.Serial = _Port
        with mock.patch.dict(sys.modules, {'serial': fake}):
            link = evre.SerialLink('COM13', 115200, 1.0)
        link.port.bytes = evre.build(1, frame.READ_RESP, 0xA000, 2, b'')
        master = evre.Master(link, slave=1, timeout=0.5)
        self.assertEqual(master.read(0xA000, 2), b'')
        self.assertEqual(link.port.changes, 0)
        self.assertLessEqual(link.port.opened_with, 0.05)

    def test_silence_ends_at_the_master_s_deadline(self):
        fake = types.ModuleType('serial')
        fake.Serial = _Port
        with mock.patch.dict(sys.modules, {'serial': fake}):
            link = evre.SerialLink('COM13', 115200, 1.0)
        master = evre.Master(link, slave=1, timeout=0.05)
        with self.assertRaises(evre.EvreError):
            master.read(0xA000, 2)


class Answers(unittest.TestCase):
    """an answer is matched by its slave, offset and count (PROTOCOL.md): a frame the device sends by itself is none"""

    def test_auto_send_frame_is_not_the_answer(self):
        block = evre.build(1, frame.READ_RESP, 0xD000, 16, bytes(range(16)))  # AUTO_SEND: the read-only block, unasked
        answer = evre.build(1, frame.READ_RESP, 0xD000, 4, b'\xAA\xBB\xCC\xDD')
        master = evre.Master(_CannedLink(block + answer), slave=1, timeout=0.5)
        self.assertEqual(master.read(0xD000, 4), b'\xAA\xBB\xCC\xDD')
        with self.assertRaises(evre.EvreError) as none:  # the frame alone answers nothing
            evre.Master(_CannedLink(block), slave=1, timeout=0.05).read(0xD000, 4)
        self.assertIsNone(none.exception.code)

    def test_another_requests_error_is_skipped(self):
        late = evre.build(1, frame.ERROR_RESP, 0xD084, 2, b'\x05')  # the refusal of an earlier, longer write
        ack = evre.build(1, frame.WRITE_ACK_RESP, 0xD084, 1)
        evre.Master(_CannedLink(late + ack), slave=1, timeout=0.5).write(0xD084, b'\x01')  # not this write's: no error
        own = evre.build(1, frame.ERROR_RESP, 0xD084, 1, b'\x03')
        with self.assertRaises(evre.EvreError) as refused:  # its own refusal still raises, with the code
            evre.Master(_CannedLink(own), slave=1, timeout=0.5).write(0xD084, b'\x01')
        self.assertEqual(refused.exception.code, 3)

    def test_a_broken_count_costs_one_answer(self):
        """a bit flipped in an answer's count makes it look 32 KB long: the next requests are answered all the same"""
        answer = evre.build(1, frame.READ_RESP, 0xD000, 4, b'\xAA\xBB\xCC\xDD')
        broken = bytearray(answer)
        broken[6] |= 0x80
        link = _CannedLink(bytes(broken))
        master = evre.Master(link, slave=1, timeout=0.05)
        with self.assertRaises(evre.EvreError):
            master.read(0xD000, 4)
        link.pieces.append(answer)
        self.assertEqual(master.read(0xD000, 4), b'\xAA\xBB\xCC\xDD')


class Opening(unittest.TestCase):
    def test_a_refused_token_closes_the_link(self):
        """as a Bus: a port left open could not be opened again with the right token"""
        closed = []

        class Link(_CannedLink):
            def __init__(self, *_):
                super().__init__(evre.build(1, frame.ERROR_RESP, 0xF000, 16, b'\x03'))

            def close(self):
                closed.append(self)

        for name, connect in (('TcpLink', lambda: evre.connect_tcp('127.0.0.1', 1, MAP, token='wrong')),
                              ('SerialLink', lambda: evre.connect_serial('COM1', device_map=MAP, token='wrong'))):
            with mock.patch('evre.device.' + name, Link), self.assertRaises(evre.EvreError):
                connect()
        self.assertEqual(len(closed), 2)


class _FakeStudio(threading.Thread):
    """EVRe Studio's JSON port as the Studio answers, canned: one client, the answers of STUDIO.md 17.3"""
    STREAMS = [{'name': 'ADC', 'rate': 10000, 'on': True, 'channels': [
        {'name': 'ADC.I_LOAD', 'type': 'i16', 'unit': 'A'}, {'name': 'ADC.V_BUS', 'type': 'i16', 'unit': 'V'}]}]

    def __init__(self):
        super().__init__(daemon=True)
        self.server = socket.socket()
        self.server.bind(('127.0.0.1', 0))
        self.server.listen(1)
        self.port = self.server.getsockname()[1]
        self.period_s = 0  # the time to a stream's first line

    def run(self):
        conn, _ = self.server.accept()
        f = conn.makefile('rw', encoding='utf-8', newline='\n')

        def send(obj):
            f.write(json.dumps(obj) + '\n')
            f.flush()
        for text in f:
            q = json.loads(text)
            if q['cmd'] == 'list':
                send({'ok': True, 'registers': [{'name': 'SUPPLY_V'}], 'streams': self.STREAMS})
            elif q['cmd'] == 'get' and 'OFF.X' in q['names']:
                send({'ok': False, 'error': 'fast stream OFF is off'})
            elif q['cmd'] == 'get':
                send({'ok': True, 'values': {n: 0.5 for n in q['names']},
                      'times': {n: 1790000000.25 for n in q['names'] if '.' in n}})
            elif q['cmd'] == 'stream':
                send({'ok': True, 'streaming': len(q['names']), 'fast': 1, 'period_ms': q.get('period_ms', q['ms'])})
                time.sleep(self.period_s)
                send({'t': 1.0, 'values': {'SUPPLY_V': 12.0}})
                send({'t': 1.1, 'fast': {'ADC.I_LOAD': {'n': 2, 'min': -1.0, 'max': 1.0, 'mean': 0.0, 'first': 10}}})
                send({'t': 1.2, 'fast': {'ADC.I_LOAD': {'n': 0, 'min': None, 'max': None, 'mean': None}}})
            elif q['cmd'] == 'stop':
                send({'t': 1.3, 'values': {'SUPPLY_V': 12.1}})  # a sample read before the stop, sent after it
                send({'ok': True})
        conn.close()


class StudioApi(unittest.TestCase):
    """evre.studio against a canned JSON port: the calls, the fast channels' lines, a refusal"""

    def setUp(self):
        fake = _FakeStudio()
        fake.start()
        self.studio = evre.connect_studio('127.0.0.1', fake.port)

    def tearDown(self):
        self.studio.close()

    def test_streams_and_values(self):
        streams = self.studio.streams()
        self.assertEqual([c['name'] for c in streams[0]['channels']], ['ADC.I_LOAD', 'ADC.V_BUS'])
        self.assertEqual(self.studio.get('SUPPLY_V', 'ADC.I_LOAD'), {'SUPPLY_V': 0.5, 'ADC.I_LOAD': 0.5})
        self.assertEqual(self.studio.fast_value('ADC.I_LOAD'), (0.5, 1790000000.25))
        with self.assertRaises(evre.EvreError) as off:
            self.studio.get('OFF.X')
        self.assertIn('is off', str(off.exception))

    def test_stream_lines(self):
        lines = []
        for line in self.studio.stream(['SUPPLY_V', 'ADC.I_LOAD'], ms=50, period_ms=100):
            lines.append(line)
            if len(lines) == 3:
                break
        self.assertEqual(lines[0], evre.Line(1.0, {'SUPPLY_V': 12.0}, None))
        self.assertEqual(lines[1].fast['ADC.I_LOAD'], evre.Summary(2, -1.0, 1.0, 0.0, 10))
        self.assertEqual(lines[2].fast['ADC.I_LOAD'], evre.Summary(0, None, None, None, None))
        self.assertEqual(self.studio.get('SUPPLY_V'), {'SUPPLY_V': 0.5})  # the stop's late sample was dropped

    def test_fast_stream(self):
        got = []
        for t, summary in self.studio.fast_stream(['ADC.I_LOAD'], period_ms=100):
            got.append((t, summary['ADC.I_LOAD'].n))
            if len(got) == 2:
                break
        self.assertEqual(got, [(1.1, 2), (1.2, 0)])

    def test_a_period_longer_than_the_timeout(self):
        """a line every 0.6 s with a timeout of 0.3 s: the wait for a line is the period's, not an answer's"""
        fake = _FakeStudio()
        fake.period_s = 0.6
        fake.start()
        with evre.connect_studio('127.0.0.1', fake.port, timeout=0.3) as studio:
            for line in studio.stream(['SUPPLY_V'], ms=600):
                self.assertEqual(line.values, {'SUPPLY_V': 12.0})
                break
            self.assertEqual(studio.get('SUPPLY_V'), {'SUPPLY_V': 0.5})
            self.assertEqual(studio.sock.gettimeout(), 0.3)


BUILD = os.environ.get('EVRE_BUILD')
SIM = os.path.join(BUILD or '', 'evre-sim.exe' if os.name == 'nt' else 'evre-sim')


@unittest.skipUnless(BUILD and os.path.exists(SIM), 'EVRE_BUILD does not name a build folder with evre-sim')
class DeviceOverTcp(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.sim = subprocess.Popen([SIM, MAP, '--port', str(PORT)], stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
        for _ in range(50):
            try:
                socket.create_connection(('127.0.0.1', PORT), 0.2).close()
                break
            except OSError:
                time.sleep(0.1)

    @classmethod
    def tearDownClass(cls):
        cls.sim.kill()
        cls.sim.wait()

    def setUp(self):
        self.dev = evre.connect_tcp('127.0.0.1', PORT, MAP, token='example-token')

    def tearDown(self):
        self.dev.close()

    def test_read(self):
        self.assertEqual(self.dev.device_id(), 0x1001)
        self.assertIsInstance(self.dev['SUPPLY_V'], float)
        both = self.dev.read('SUPPLY_V', 'SUPPLY_I')
        self.assertEqual(set(both), {'SUPPLY_V', 'SUPPLY_I'})
        everything = self.dev.read_all()
        self.assertIn('SETPOINT', everything)
        self.assertEqual(everything['FAN_SPEED'], 30)  # its default, as the simulator starts it

    def test_write(self):
        self.assertEqual(self.dev.write('FAN_SPEED', 40), 40)
        self.dev['LED_MODE'] = 'blink'
        self.assertEqual(self.dev.decoded('LED_MODE'), 'blink')
        with self.assertRaises(evre.EvreError):
            self.dev.write('FAN_SPEED', 150)  # past the map's max
        self.assertEqual(self.dev.write('FAN_SPEED', 150, force=True), 150)
        with self.assertRaises(evre.EvreError):
            self.dev.write('MOTOR_SPEED', 10)  # danger
        with self.assertRaises(evre.EvreError):
            self.dev.write('SUPPLY_V', 1)  # read-only
        self.dev.write('FAN_SPEED', 0)

    def test_device_errors(self):
        with self.assertRaises(evre.EvreError) as caught:
            self.dev.read_raw(0x0100, 2)  # in no register
        self.assertEqual(caught.exception.code, 4)


FAST = os.path.join(BUILD or '', 'evre_fake_fast.exe' if os.name == 'nt' else 'evre_fake_fast')
BUS_PORT = 1215


@unittest.skipUnless(BUILD and os.path.exists(FAST), 'EVRE_BUILD does not name a build folder with evre_fake_fast')
class BusOverTcp(unittest.TestCase):
    """two devices of the example map on one link (evre_fake_fast --node), as a bus file names them"""

    @classmethod
    def setUpClass(cls):
        cls.tmp = tempfile.TemporaryDirectory()
        cls.bus_file = os.path.join(cls.tmp.name, 'bus.json')
        with open(cls.bus_file, 'w', encoding='utf-8') as fh:
            json.dump({'format': 'evre-bus/1', 'devices': [{'name': 'D1', 'slave': 1, 'map': os.path.abspath(MAP)},
                                                           {'name': 'D2', 'slave': 2, 'map': os.path.abspath(MAP)}]}, fh)
        cls.fake = subprocess.Popen([FAST, str(BUS_PORT), MAP, 'example-token', '--slave', '1', '--node', '2=' + MAP],
                                    stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
        for _ in range(50):
            try:
                socket.create_connection(('127.0.0.1', BUS_PORT), 0.2).close()
                break
            except OSError:
                time.sleep(0.1)

    @classmethod
    def tearDownClass(cls):
        cls.fake.kill()
        cls.fake.wait()
        cls.tmp.cleanup()

    def setUp(self):
        self.bus = evre.connect_bus_tcp('127.0.0.1', BUS_PORT, self.bus_file, token='example-token')

    def tearDown(self):
        self.bus.close()

    def test_names(self):
        self.bus['D1_FAN_SPEED'] = 11
        self.bus['D2']['FAN_SPEED'] = 22
        self.assertEqual(self.bus.read('D1_FAN_SPEED', 'D2_FAN_SPEED'), {'D1_FAN_SPEED': 11, 'D2_FAN_SPEED': 22})
        self.assertEqual(self.bus['D2'].device_id(), 0x1001)
        with self.assertRaises(evre.EvreError):
            self.bus['D7_FAN_SPEED']

    def test_broadcast(self):
        self.assertEqual(self.bus.broadcast('FAN_SPEED', 33), {'D1_FAN_SPEED': 33, 'D2_FAN_SPEED': 33})
        self.assertEqual(self.bus.broadcast('D2_FAN_SPEED', 0), {'D1_FAN_SPEED': 0, 'D2_FAN_SPEED': 0})
        self.assertIsNone(self.bus.broadcast_refusal(0xA004, 2))      # CONFIG: every device has it
        self.assertIsNotNone(self.bus.broadcast_refusal(0xA000, 2))   # DEVICE_ID: read-only
        with self.assertRaises(evre.EvreError):
            self.bus.broadcast('UPTIME', 5)                           # read-only in the map
        with self.assertRaisesRegex(evre.EvreError, 'AUTO_SEND'):
            self.bus.broadcast('CONFIG', 0x4F08, force=True)          # every device sending by itself at once
        self.assertEqual(self.bus.broadcast('CONFIG', 0x4F00, force=True), {'D1_CONFIG': 0x4F01, 'D2_CONFIG': 0x4F01})
        self.bus.broadcast('CONFIG', 0, force=True)

    def test_tokens(self):
        """tokens={name: token} wins over token= for those devices; a refused token stops the connect"""
        with evre.connect_bus_tcp('127.0.0.1', BUS_PORT, self.bus_file, token='wrong-token',
                                  tokens={'D1': 'example-token', 'D2': 'example-token'}) as bus:
            self.assertEqual(bus['D2'].device_id(), 0x1001)
        with self.assertRaises(evre.EvreError):
            evre.connect_bus_tcp('127.0.0.1', BUS_PORT, self.bus_file, token='example-token', tokens={'D2': 'wrong-token'})


LOGIN_PORT = 1216


@unittest.skipUnless(BUILD and os.path.exists(FAST), 'EVRE_BUILD does not name a build folder with evre_fake_fast')
class LoginRequired(unittest.TestCase):
    """a device that requires a login (evre_fake_fast --login-required): code 13, named "login required" """

    @classmethod
    def setUpClass(cls):
        cls.fake = subprocess.Popen([FAST, str(LOGIN_PORT), MAP, 'example-token', '--login-required'],
                                    stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
        for _ in range(50):
            try:
                socket.create_connection(('127.0.0.1', LOGIN_PORT), 0.2).close()
                break
            except OSError:
                time.sleep(0.1)

    @classmethod
    def tearDownClass(cls):
        cls.fake.kill()
        cls.fake.wait()

    def test_name(self):
        self.assertEqual(frame.ERRORS[13], 'login required')

    def test_without_and_with_a_session(self):
        with evre.connect_tcp('127.0.0.1', LOGIN_PORT, MAP) as dev:
            with self.assertRaisesRegex(evre.EvreError, 'login required') as caught:
                dev.read_raw(0xA000, 2)
            self.assertEqual(caught.exception.code, 13)
        with evre.connect_tcp('127.0.0.1', LOGIN_PORT, MAP, token='example-token') as dev:
            self.assertEqual(dev.device_id(), 0x1001)


if __name__ == '__main__':
    unittest.main()


def _piece(name, body):
    return name + struct.pack('<I', len(body)) + body


def _block(first, values, flags=0):
    """a block of the example fast stream: records of two i16"""
    return struct.pack('<IHBB', first, len(values), flags, 0) + b''.join(struct.pack('<hh', a, b) for a, b in values)


class Recordings(unittest.TestCase):
    """a .evrs made here: the head, the numbers across a gap and the 32-bit wrap, a new start, the times, a cut"""

    def make(self, path, cut=0):
        stream = {'name': 'ADC', 'addr': '0xDC00', 'size': 1024, 'rate': 1000,
                  'channels': [{'name': 'I_LOAD', 'type': 'i16', 'unit': 'A', 'scale': 0.5},
                               {'name': 'V_BUS', 'type': 'i16', 'unit': 'V'}]}
        head = json.dumps({'format': 'evre-fast-rec/1', 'device': 'example', 'stream': stream,
                           'start': '2026-10-05T12:00:00.000', 'start_s': 3.0}).encode()
        data = _piece(b'EVRS', head)
        first = 0xFFFFFFFE  # two before the wrap
        data += _piece(b'TIME', struct.pack('<Qd', first, 10.0))
        data += _piece(b'BLK ', _block(first, [(2, 20), (4, 40), (6, 60)], 0x01))   # 3 records over the wrap
        data += _piece(b'XTRA', b'skipped')
        data += _piece(b'BLK ', _block(4, [(8, 80)], 0x02))                        # records 2, 3 lost (LOST)
        data += _piece(b'TIME', struct.pack('<Qd', 0x100000004, 10.006))
        data += _piece(b'BLK ', _block(5, [(10, 100)], 0x00))
        data += _piece(b'TIME', struct.pack('<Qd', 0, 20.0))
        data += _piece(b'BLK ', _block(0, [(12, 120), (14, 140)], 0x01))          # a new start
        data += _piece(b'BLK ', _block(7, [(1, 1)])[:-1])                          # a bad block (one byte short)
        with open(path, 'wb') as fh:
            fh.write(data[:len(data) - cut] if cut else data)

    def test_read(self):
        with tempfile.TemporaryDirectory() as tmp:
            path = os.path.join(tmp, 'run.ADC.evrs')
            self.make(path)
            rec = evre.read_recording(path)
            self.assertEqual((rec.device, rec.stream['name'], rec.start_s), ('example', 'ADC', 3.0))
            self.assertEqual(rec.numbers, [0xFFFFFFFE, 0xFFFFFFFF, 0x100000000, 0x100000004, 0x100000005, 0, 1])
            self.assertEqual(rec.values['I_LOAD'], [1.0, 2.0, 3.0, 4.0, 5.0, 6.0, 7.0])
            self.assertEqual(rec.values['V_BUS'], [20, 40, 60, 80, 100, 120, 140])
            self.assertEqual((rec.gaps, rec.lost, rec.starts), ([(3, 3)], 3, [0, 5]))
            self.assertEqual((rec.blocks, rec.bad_blocks, rec.cut), (4, 1, False))
            # 6 ms between the marks over 6 records: 1 ms a record; the new start from its own mark at the map's rate
            for got, want in zip(rec.times, [10.0, 10.001, 10.002, 10.006, 10.007, 20.0, 20.001]):
                self.assertAlmostEqual(got, want, places=9)

    def test_cut_and_refused(self):
        with tempfile.TemporaryDirectory() as tmp:
            path = os.path.join(tmp, 'cut.evrs')
            self.make(path, cut=3)  # inside the last piece
            rec = evre.read_recording(path)
            self.assertTrue(rec.cut)
            self.assertEqual(rec.blocks, 4)
            other = os.path.join(tmp, 'run.csv')
            with open(other, 'w') as fh:
                fh.write('time_s,datetime\n')
            with self.assertRaises(ValueError):
                evre.read_recording(other)


EVRE = os.path.join(BUILD or '', 'evre.exe' if os.name == 'nt' else 'evre')
FAST_MAP = os.path.join(HERE, '..', '..', 'maps', 'example_fast.json')
FAST_PORT = 1216


@unittest.skipUnless(BUILD and os.path.exists(FAST) and os.path.exists(EVRE),
                     'EVRE_BUILD does not name a build folder with evre and evre_fake_fast')
class RecordedStream(unittest.TestCase):
    """evre_fake_fast's stream (every 5th block lost) live with dev.stream, and written by evre record and read back:
    the device's waves, the gaps counted"""

    @classmethod
    def setUpClass(cls):
        cls.fake = subprocess.Popen([FAST, str(FAST_PORT), FAST_MAP, 'example-token', '--fast-lose', '5'],
                                    stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
        for _ in range(50):
            try:
                socket.create_connection(('127.0.0.1', FAST_PORT), 0.2).close()
                break
            except OSError:
                time.sleep(0.1)

    @classmethod
    def tearDownClass(cls):
        cls.fake.kill()
        cls.fake.wait()

    def check_waves(self, numbers, values, rate):
        for i in range(0, len(numbers), 97):  # the fake device's waves (FastSource::wave): 50 and 100 Hz
            t = numbers[i] / rate
            self.assertAlmostEqual(values['I_LOAD'][i], round(13000 * math.sin(2 * math.pi * 50 * t)) * 0.0005)
            self.assertAlmostEqual(values['V_BUS'][i], round(13000 * math.sin(2 * math.pi * 100 * t + 1)) * 0.001)

    def test_live(self):
        """dev.stream: switched on, its blocks for a second (numbers, gaps, the waves), switched off at the end"""
        with evre.connect_tcp('127.0.0.1', FAST_PORT, FAST_MAP, token='example-token') as dev:
            blocks = list(dev.stream('adc', seconds=1))
            self.assertEqual(dev['ADC_STREAM'], 0)
        self.assertGreater(len(blocks), 20)
        self.assertTrue(blocks[0].new_start)
        self.assertGreater(sum(b.lost for b in blocks), 0)  # every 5th block not sent
        for a, b in zip(blocks, blocks[1:]):
            self.assertEqual(b.first, a.first + a.count + b.lost)
        numbers = [b.first + k for b in blocks for k in range(b.count)]
        values = {name: [v for b in blocks for v in b.values[name]] for name in ('I_LOAD', 'V_BUS')}
        self.check_waves(numbers, values, 10000)

    def test_record_and_read(self):
        with tempfile.TemporaryDirectory() as tmp:
            path = os.path.join(tmp, 'adc.evrs')
            done = subprocess.run([EVRE, 'record', '--tcp', '127.0.0.1:%d' % FAST_PORT, '--map', FAST_MAP,
                                   '--stream', 'ADC', '-o', path, '--seconds', '1'], capture_output=True, timeout=30)
            self.assertEqual(done.returncode, 0, done.stderr)
            rec = evre.read_recording(path)
        self.assertGreater(len(rec.numbers), 5000)
        self.assertEqual(len(rec.times), len(rec.numbers))
        self.assertGreater(rec.lost, 0)
        self.assertEqual(rec.lost, sum(n for _, n in rec.gaps))
        self.check_waves(rec.numbers, rec.values, rec.stream['rate'])
        self.assertTrue(all(b > a for a, b in zip(rec.times, rec.times[1:])))
