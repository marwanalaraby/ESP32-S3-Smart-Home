#!/usr/bin/env python3
"""Verify editable dashboard assets are embedded in the actual built image."""
import gzip
import argparse
from pathlib import Path
from embed_web import generate

parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument('--environment', default='waveshare_nano_m',
                    choices=('waveshare_nano_m', 'waveshare_n8r8'))
args = parser.parse_args()
root = Path(__file__).resolve().parents[1]
assert (root/'.pio/generated/web_assets.h').read_bytes() == generate(root), 'Stale embedded asset header'
image = (root/'.pio/build'/args.environment/'firmware.bin').read_bytes()
print('Checking built target:', args.environment)
for filename in ('index.html', 'styles.css', 'app.js', 'services.js'):
    raw = (root/'web'/filename).read_bytes()
    compressed = gzip.compress(raw, compresslevel=9, mtime=0)
    assert gzip.decompress(compressed) == raw
    at = image.find(compressed)
    assert at >= 0, 'Asset absent from the compiled image: '+filename
    print(f'PASS: {filename}: {len(raw)} source bytes, {len(compressed)} gzip bytes, image offset {at}')
print('PASS: all four dashboard assets exactly match the actual compiled ESP32-S3 image.')
