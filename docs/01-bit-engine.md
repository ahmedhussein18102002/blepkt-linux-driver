# Phase 2 — packet processing, from bits to C
A legacy LE packet consists conceptually of preamble, access address, PDU and
CRC. This core handles only PDU and CRC; it assumes the caller already has the
PDU bytes (including header) and knows the channel and seed. For teaching we
allow 0–257 bytes, including malformed PDUs. The receive operation checks CRC
but does not validate Bluetooth packet fields or authenticate data.

## CRC
A polynomial remainder detects accidental changes. Hardware uses 24 flip-flops,
a feedback XOR, and taps at positions 10,9,6,4,3,1,0 (0x65b). For each PDU bit
starting at bit 0 of each byte, XOR it with register bit 23. Shift left, discard
bit 24, XOR the taps if feedback=1. E.g. 0x800000 and input 0 => feedback 1,
next 0x00065b. Advertising seed is commonly 0x555555; callers supply it.
The 24-bit numeric result is **not** a little-endian transmitted integer:
send bit 23 first, stored in bit 0 of the first CRC byte.

## Whitening
The 7-bit shift register has period 127. In our representation bit 0 is the next
mask bit and initial state is 0x40 | channel. Each step shifts right then XORs
0x44 when the old bit 0 was 1. XOR the sampled bit into the packet. This
spreads runs of zeros and ones; applying identical mask twice restores input.
It is not encryption. Reset only at the beginning of a packet, not before CRC.

TX: PDU -> CRC -> append wire-order CRC -> whiten entire frame.
RX: frame -> dewhiten entire frame -> compute CRC on PDU -> compare received
CRC -> release clear PDU only on match. C returns numeric computed CRC even
on mismatch. Output length is zero on mismatch.

Worked vector: PDU 00 03 42 4c 45, seed 555555. Computed state 945073,
serialized CRC 29 0a ce. Channel 37 first mask bytes 8d d2.
Read model/ble_model.py for a list-of-bits oracle, then model/ble_bits.c
for fixed-width arithmetic (portable to kernel and emulator).
```sh
make test-model
```
Tests compare C/Python on 40 channels, nine lengths, random seeds (fixed random
seed), invalid arguments and single-bit corruption; also check two externally
published reference values. Exercise: trace CRC and whitening by hand for
a one-byte input; change a tap and watch the reference test fail.

References (official, for algorithm definitions and vectors):
- Bluetooth Core 7.0, Vol 6 Part B §§3.1.1, 3.2:
  https://www.bluetooth.com/wp-content/uploads/Files/Specification/HTML/Core_v7.0/out/en/low-energy-controller/linklayer-ll--specification.html
- Bluetooth Core 6.0 Vol 6 Part C §§2.1, 4.1:
  https://www.bluetooth.com/wp-content/uploads/Files/Specification/HTML/Core-60/out/en/low-energy-controller/sample-data.html
