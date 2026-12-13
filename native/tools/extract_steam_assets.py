#!/usr/bin/env python3
"""Reproduce the graphics/waveform C tables from the verified Steam installation."""
import argparse
import hashlib
import json
from pathlib import Path
import zipfile
import zlib

DLL_SHA = '5bb94ff88f87835374d865af00686e9f3a4ed03f12963e579a2403a7584c34f8'
ASSETS = [
    ('waveforms', 0x56710, 256, '7a2815b4'),
    ('palette', 0x56810, 32, '54603c6b'),
    ('sprite_colors', 0x56830, 256, '4a04bb6b'),
    ('character_colors', 0x56930, 256, '59b6edab'),
    ('sprites', 0x56a30, 8192, None),
    ('characters', 0x58a30, 4096, '58b2f47c'),
]
PROGRAMS = [
    ('gg1-7.2c', 0x64a00, 'd016686b'), ('gg1-5.3f', 0x65a00, 'bb5caae3'),
    ('gg1-1b.3p', 0x66a00, 'ab036c9f'), ('gg1-2b.3m', 0x67a00, 'd9232240'),
    ('gg1-3.2m', 0x68a00, '753ce503'), ('gg1-4b.2l', 0x69a00, '499fcc76'),
]

def read_plugin(path):
    if path.is_dir(): path = path / 'GALAGA_Data' / 'Plugins' / 'Release_1.dll'
    if path.suffix.lower() == '.zip':
        with zipfile.ZipFile(path) as archive:
            candidates = [n for n in archive.namelist() if n.replace('\\','/').lower().endswith('/plugins/release_1.dll')]
            if len(candidates) != 1: raise ValueError('Expected exactly one GALAGA native plugin')
            return archive.read(candidates[0])
    return path.read_bytes()

def generate(data):
    if hashlib.sha256(data).hexdigest() != DLL_SHA:
        raise ValueError('This is not the reviewed Steam GALAGA plugin; review its layout first')
    lines = ['/* Generated from reviewed Steam graphics/waveforms; no CPU program bytes. */', '#include "galaga_media.h"', '']
    metadata = {'native_plugin': {'path': 'GALAGA_Data/Plugins/Release_1.dll', 'size': len(data), 'sha256': DLL_SHA},
                'arcade_revision': 'Namco Rev. B', 'data': [], 'programs_identified_but_not_bundled': []}
    for name, offset, size, crc in ASSETS:
        part = data[offset:offset + size]
        checksum = f'{zlib.crc32(part):08x}'
        if crc and checksum != crc: raise ValueError(f'Bad {name} checksum')
        metadata['data'].append({'name': name, 'file_offset': hex(offset), 'size': size, 'crc32': checksum, 'sha256': hashlib.sha256(part).hexdigest()})
        lines.append(f'const uint8_t galaga_{name}[{size}] = {{')
        lines.extend('    ' + ','.join(f'0x{b:02x}' for b in part[i:i+16]) + ',' for i in range(0, size, 16))
        lines.extend(['};', ''])
    for name, offset, crc in PROGRAMS:
        part = data[offset:offset + 4096]
        if f'{zlib.crc32(part):08x}' != crc: raise ValueError(f'Bad {name} checksum')
        metadata['programs_identified_but_not_bundled'].append({'chip': name, 'file_offset': hex(offset), 'size': 4096, 'crc32': crc, 'sha256': hashlib.sha256(part).hexdigest()})
    return '\n'.join(lines), metadata

def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('installation', type=Path, help='GALAGA folder, original ZIP, or Release_1.dll')
    p.add_argument('--output', type=Path, default=Path(__file__).resolve().parents[1])
    args = p.parse_args()
    source, metadata = generate(read_plugin(args.installation))
    (args.output / 'assets').mkdir(parents=True, exist_ok=True)
    (args.output / 'recovery').mkdir(parents=True, exist_ok=True)
    (args.output / 'assets' / 'data.c').write_text(source, encoding='utf-8')
    (args.output / 'recovery' / 'steam-data.json').write_text(json.dumps(metadata, indent=2) + '\n', encoding='utf-8')
    print(f'Recovered {sum(x[2] for x in ASSETS):,} graphics/waveform bytes; identified all six original program chips; bundled no CPU program chips')

if __name__ == '__main__': main()
