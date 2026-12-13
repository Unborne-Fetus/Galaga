"""Check that reviewed non-program data and provenance stay in sync."""
import hashlib
import json
from pathlib import Path
import re
import unittest
import zlib
ROOT=Path(__file__).resolve().parents[2]

class ReviewedData(unittest.TestCase):
    def test_checked_in_graphics_and_waveforms(self):
        metadata=json.loads((ROOT/'native/recovery/steam-data.json').read_text())
        source=(ROOT/'native/assets/data.c').read_text()
        tables=dict(re.findall(r'const uint8_t galaga_(\w+)\[\d+\] = \{([^}]+)\}',source))
        self.assertEqual(set(tables),{item['name'] for item in metadata['data']})
        for item in metadata['data']:
            with self.subTest(name=item['name']):
                data=bytes(int(v,16) for v in re.findall(r'0x([0-9a-f]{2})',tables[item['name']]))
                self.assertEqual(len(data),item['size'])
                self.assertEqual(hashlib.sha256(data).hexdigest(),item['sha256'])
                self.assertEqual(f'{zlib.crc32(data):08x}',item['crc32'])
        self.assertEqual(len(metadata['programs_identified_but_not_bundled']),6)

if __name__=='__main__': unittest.main()
