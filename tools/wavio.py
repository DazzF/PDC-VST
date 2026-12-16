"""Minimal WAV reading and writing with the standard library only.

Reads PCM 16/24/32-bit and IEEE float 32/64-bit, including WAVE_FORMAT_EXTENSIBLE,
which is what Ableton Live exports. Writes 24-bit PCM. Samples are floats in [-1, 1],
returned as one list per channel.
"""

import struct

PCM = 1
IEEE_FLOAT = 3
EXTENSIBLE = 0xFFFE


def read_wav(path):
    """Returns (sample_rate, channels) where channels is a list of lists of floats."""
    with open(path, "rb") as f:
        data = f.read()

    if data[0:4] != b"RIFF" or data[8:12] != b"WAVE":
        raise ValueError(f"{path} is not a RIFF/WAVE file")

    fmt = None
    frames = None
    pos = 12

    while pos + 8 <= len(data):
        chunk_id = data[pos:pos + 4]
        size = struct.unpack_from("<I", data, pos + 4)[0]
        body = data[pos + 8:pos + 8 + size]

        if chunk_id == b"fmt ":
            tag, n_channels, rate, _, _, bits = struct.unpack_from("<HHIIHH", body, 0)
            if tag == EXTENSIBLE:
                tag = struct.unpack_from("<H", body, 24)[0]  # first two bytes of the sub-format GUID
            fmt = (tag, n_channels, rate, bits)
        elif chunk_id == b"data":
            frames = body

        pos += 8 + size + (size & 1)  # chunks are word aligned

    if fmt is None or frames is None:
        raise ValueError(f"{path} has no fmt or data chunk")

    tag, n_channels, rate, bits = fmt
    width = bits // 8
    count = len(frames) // (width * n_channels)

    if tag == IEEE_FLOAT and bits == 32:
        values = struct.unpack_from(f"<{count * n_channels}f", frames)
    elif tag == IEEE_FLOAT and bits == 64:
        values = struct.unpack_from(f"<{count * n_channels}d", frames)
    elif tag == PCM and bits == 16:
        values = [v / 32768.0 for v in struct.unpack_from(f"<{count * n_channels}h", frames)]
    elif tag == PCM and bits == 32:
        values = [v / 2147483648.0 for v in struct.unpack_from(f"<{count * n_channels}i", frames)]
    elif tag == PCM and bits == 24:
        values = []
        for i in range(count * n_channels):
            b = frames[i * 3:i * 3 + 3]
            values.append(int.from_bytes(b, "little", signed=True) / 8388608.0)
    else:
        raise ValueError(f"unsupported WAV format: tag {tag}, {bits} bits")

    channels = [list(values[c::n_channels]) for c in range(n_channels)]
    return rate, channels


def write_wav(path, rate, channels):
    """Writes 24-bit PCM. channels is a list of equal-length lists of floats."""
    n_channels = len(channels)
    count = len(channels[0])
    out = bytearray()

    for i in range(count):
        for c in range(n_channels):
            v = max(-1.0, min(1.0, channels[c][i]))
            out += int(round(v * 8388607)).to_bytes(3, "little", signed=True)

    header = struct.pack("<4sI4s", b"RIFF", 36 + len(out), b"WAVE")
    fmt = struct.pack("<4sIHHIIHH", b"fmt ", 16, PCM, n_channels, rate,
                      rate * n_channels * 3, n_channels * 3, 24)
    data = struct.pack("<4sI", b"data", len(out))

    with open(path, "wb") as f:
        f.write(header + fmt + data + out)
