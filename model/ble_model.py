"""Readable, bit-list reference designed independently of the C loops."""
def bits(data):
    return [(byte >> j) & 1 for byte in data for j in range(8)]


def pack(stream):
    return bytes(sum(v << j for j, v in enumerate(stream[i:i+8]))
                 for i in range(0, len(stream), 8))


def crc24(data, seed=0x555555):
    state = [(seed >> j) & 1 for j in range(24)]
    for bit in bits(data):
        feedback = state[-1] ^ bit
        state = [0] + state[:-1]
        for tap in (0, 1, 3, 4, 6, 9, 10):
            state[tap] ^= feedback
    return sum(v << j for j, v in enumerate(state))


def crc_wire(crc):
    return pack([(crc >> j) & 1 for j in range(23, -1, -1)])


def whiten(data, channel):
    if not 0 <= channel <= 39:
        raise ValueError("channel")
    state = [(channel >> j) & 1 for j in range(6)] + [1]
    stream = []
    for bit in bits(data):
        mask = state.pop(0)
        state.append(mask)
        state[2] ^= mask
        stream.append(bit ^ mask)
    return pack(stream)


def process(mode, channel, seed, data):
    if (not 0 <= channel <= 39 or not 0 <= seed <= 0xffffff
            or mode not in (0, 1) or (mode == 0 and len(data) > 257)
            or (mode == 1 and not 3 <= len(data) <= 260)):
        return 1, b"", 0
    if mode == 0:
        crc = crc24(data, seed)
        return 0, whiten(data + crc_wire(crc), channel), crc
    plain = whiten(data, channel)
    crc = crc24(plain[:-3], seed)
    return (0, plain[:-3], crc) if crc_wire(crc) == plain[-3:] else (2, b"", crc)
