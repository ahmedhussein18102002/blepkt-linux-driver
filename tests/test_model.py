import ctypes as c
import random
import sys
import unittest
from pathlib import Path
ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "model"))
from ble_model import crc24, crc_wire, whiten, process

lib = c.CDLL(str(ROOT / "build/libble.so"))
U32 = c.c_uint32
Buf = c.c_uint8 * 260
lib.bp_process.argtypes = [U32, U32, U32, c.POINTER(c.c_uint8), U32,
                           c.POINTER(c.c_uint8), c.POINTER(U32), c.POINTER(U32)]
lib.bp_process.restype = U32


def run_c(mode, channel, seed, data):
    src, dst = Buf(), Buf()
    src[:len(data)] = data
    n, crc = U32(), U32()
    code = lib.bp_process(mode, channel, seed, src, len(data), dst,
                          c.byref(n), c.byref(crc))
    return code, bytes(dst[:n.value]), crc.value


class ModelTests(unittest.TestCase):
    def test_spec(self):
        pdu = bytes.fromhex("0003424c45")
        self.assertEqual(crc_wire(crc24(pdu)), bytes.fromhex("290ace"))
        # Core 6.0 Vol 6 Part C §4.1, ch 37 first 16 bits (LSB packed).
        self.assertEqual(whiten(bytes(2), 37), bytes.fromhex("8dd2"))
        self.assertEqual(run_c(0, 37, 0x555555, pdu), process(0, 37, 0x555555, pdu))

    def test_all_channels_and_sizes(self):
        rng = random.Random(2026)
        for channel in range(40):
            for n in (0, 1, 2, 3, 4, 31, 64, 255, 257):
                data = rng.randbytes(n)
                seed = rng.randrange(1 << 24)
                tx = run_c(0, channel, seed, data)
                self.assertEqual(tx, process(0, channel, seed, data))
                self.assertEqual(run_c(1, channel, seed, tx[1]), (0, data, tx[2]))
                corrupted = bytes([tx[1][0] ^ 1]) + tx[1][1:]
                self.assertEqual(run_c(1, channel, seed, corrupted),
                                 process(1, channel, seed, corrupted))
                self.assertEqual(run_c(1, channel, seed, corrupted)[0], 2)

    def test_invalid(self):
        for mode, channel, seed, data in [(2, 0, 0, b""), (0, 40, 0, b""),
                                         (0, 0, 1<<24, b""), (0, 0, 0, bytes(258)),
                                         (1, 0, 0, b"xx")]:
            self.assertEqual(run_c(mode, channel, seed, data), (1, b"", 0))


if __name__ == "__main__":
    unittest.main(verbosity=2)
