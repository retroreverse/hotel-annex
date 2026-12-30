"""Reader for InstallShield 3 archives (DATA.Z): the directory, and PKWARE DCL "imploded" members.

    python3 -I tools/installz.py archive.z            list the members
    python3 -I tools/installz.py archive.z folder     also extract them"""
import struct, sys
from pathlib import Path


def _codes(packed):
    """Canonical Huffman table from (repeat, length) pairs: {(length, code): symbol}."""
    lengths = [n for repeat, n in packed for _ in range(repeat)]
    table, code = {}, 0
    for length in range(1, 16):
        for symbol, n in enumerate(lengths):
            if n == length: table[length, code] = symbol; code += 1
        code <<= 1
    return table


# Code lengths of the two fixed tables of binary mode, as (repeat, length)
LENGTHS = _codes([(1, 2), (3, 3), (3, 4), (4, 5), (3, 6), (2, 7)])
DISTANCES = _codes([(1, 2), (2, 4), (4, 5), (15, 6), (26, 7), (16, 8)])
BASE = (3, 2, 4, 5, 6, 7, 8, 9, 10, 12, 16, 24, 40, 72, 136, 264)
EXTRA = (0, 0, 0, 0, 0, 0, 0, 0, 1, 2, 3, 4, 5, 6, 7, 8)


def explode(data):
    literal, window = data[0], data[1]
    assert literal == 0 and 4 <= window <= 6, 'only binary mode is supported'
    position, value, held, out = 2, 0, 0, bytearray()

    def bits(n):
        nonlocal position, value, held
        while held < n: value |= data[position] << held; position += 1; held += 8
        got = value & (1 << n) - 1
        value >>= n; held -= n
        return got

    def symbol(table):
        code = 0
        for length in range(1, 16):
            code = code << 1 | bits(1) ^ 1                      # the codes are stored inverted
            if (length, code) in table: return table[length, code]
        raise ValueError('bad code')

    while True:
        if not bits(1): out.append(bits(8)); continue
        s = symbol(LENGTHS)
        length = BASE[s] + bits(EXTRA[s])
        if length == 519: return bytes(out)
        low = 2 if length == 2 else window
        distance = (symbol(DISTANCES) << low) + bits(low) + 1
        for _ in range(length): out.append(out[-distance])


def members(archive):
    """Yield (name, DOS date, DOS time, size, imploded bytes)."""
    b = Path(archive).read_bytes() if not isinstance(archive, bytes) else archive
    assert struct.unpack_from('<I', b)[0] == 0x8c655d13, 'not an InstallShield 3 archive'
    files, p = struct.unpack_from('<H', b, 12)[0], struct.unpack_from('<I', b, 0x33)[0]
    for _ in range(files):
        size, packed, start, date, time = struct.unpack_from('<3I2H', b, p + 3)
        entry, n = struct.unpack_from('<H', b, p + 23)[0], b[p + 29]
        yield b[p + 30:p + 30 + n].decode('ascii'), date, time, size, b[start:start + packed]
        p += entry


def read(archive, name):
    """The contents of one member."""
    size, packed = next(m[3:] for m in members(archive) if m[0] == name)
    data = explode(packed)
    assert len(data) == size, name
    return data


def main():
    if len(sys.argv) > 2: Path(sys.argv[2]).mkdir(parents=True, exist_ok=True)
    for name, d, t, size, packed in members(sys.argv[1]):
        data = explode(packed)
        assert len(data) == size, name
        print(f'{name:14}{size:8}  {1980 + (d >> 9)}-{d >> 5 & 15:02}-{d & 31:02} {t >> 11:02}:{t >> 5 & 63:02}:{(t & 31) * 2:02}')
        if len(sys.argv) > 2: (Path(sys.argv[2]) / Path(name).name).write_bytes(data)


if __name__ == '__main__': main()
