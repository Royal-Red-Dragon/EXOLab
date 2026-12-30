#!/usr/bin/env python3
"""Apply the validated EXO-45S animation-variable wiring to EXO-45M's
private HD2SDK-exported Patriot state machine.

Only ten 4-byte words inside the Soldier's state-machine payload change:
  * 9 fixed 4.0f animation blend expressions -> encoded variable #2
  * variable #2 default 0.0f -> Scout's verified 2.6666667f
The Soldier's model/Unit, bones, physics, and custom resource ID are untouched.

Usage:
  python patch_soldier_state_machine.py path/to/data/9ba626afa44a3aa3.patch_0
  python patch_soldier_state_machine.py path/to/data/9ba626afa44a3aa3.patch_0 --check
"""
from __future__ import annotations
from pathlib import Path
import argparse
import struct
import hashlib

SOLDIER = 0x6441AA457BC27F7C
STATE_MACHINE_TYPE = 0xA486D4045106165C
VARIABLE_EXPR = bytes.fromhex('02 00 90 7f')
LITERAL_BLEND = struct.pack('<f', 4.0)
VARIABLE_DEFAULT = struct.pack('<f', 8.0 / 3.0)
ZERO = struct.pack('<f', 0.0)
BLEND_OFFSETS = (0x534, 0xB0C, 0x12CC, 0x1B64, 0x2514,
                 0x2CB4, 0x34E4, 0x3E94, 0x4634)
DEFAULT_OFFSET = 0x770C
STATE_MACHINE_LENGTH = 0x8174


def patch(path: Path, *, check_only: bool = False):
    data = bytearray(path.read_bytes())
    if len(data) < 0x230 or data[:4] != bytes.fromhex('11 00 00 f0'):
        raise ValueError('Not the expected HD2SDK patch archive')
    count = struct.unpack_from('<I', data, 8)[0]
    if not 1 <= count <= 128:
        raise ValueError('Unexpected resource count')
    # Patch resource entries begin at offset 0xe8, each 0x50 bytes. This
    # includes the compact four-resource HD2SDK Patriot export provided.
    sm = None
    for i in range(count):
        hdr = 0xe8 + 0x50 * i
        if hdr + 0x40 > len(data):
            raise ValueError('Truncated patch header')
        unit_id, type_id, start = struct.unpack_from('<QQQ', data, hdr)
        length = struct.unpack_from('<Q', data, hdr + 0x38)[0]
        if unit_id == SOLDIER and type_id == STATE_MACHINE_TYPE:
            if sm is not None:
                raise ValueError('Duplicate Soldier state machine entry')
            sm = (start, length)
    if sm is None:
        raise ValueError('Soldier private state machine not found in archive')
    start, length = sm
    if length != STATE_MACHINE_LENGTH or start + length > len(data):
        raise ValueError('Unexpected state-machine length or range')
    mutations = []
    for rel, old, new in [(i, LITERAL_BLEND, VARIABLE_EXPR) for i in BLEND_OFFSETS] + [(DEFAULT_OFFSET, ZERO, VARIABLE_DEFAULT)]:
        pos = start + rel
        cur = bytes(data[pos:pos + 4])
        if cur == new:
            continue  # Idempotent, already converted
        if cur != old:
            raise ValueError(f'Unexpected state machine byte pattern at +0x{rel:x}: {cur.hex()}')
        data[pos:pos + 4] = new
        mutations.append(rel)
    if check_only and mutations:
        raise ValueError(f'Not yet patched; {len(mutations)} changes still needed')
    if not check_only:
        path.write_bytes(data)
    smdata = data[start:start + length]
    print(f'Private Soldier state machine at file offset 0x{start:x}, length {length}')
    print(f'Changed {len(mutations)} 4-byte words ({len(mutations) * 4} bytes written); '+
          ('validated' if check_only else 'patched'))
    print('State-machine SHA256:', hashlib.sha256(smdata).hexdigest())
    return bytes(smdata)


if __name__ == '__main__':
    arg = argparse.ArgumentParser(description=__doc__)
    arg.add_argument('archive', type=Path)
    arg.add_argument('--check', action='store_true')
    args = arg.parse_args()
    patch(args.archive, check_only=args.check)
