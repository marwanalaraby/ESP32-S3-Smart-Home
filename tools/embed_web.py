#!/usr/bin/env python3
"""Deterministically embed editable web assets as gzip arrays in ignored .pio/."""
import argparse
import gzip
from pathlib import Path

def generate(root):
    assets = [('index.html', '/', 'text/html; charset=utf-8'),
              ('styles.css', '/styles.css', 'text/css; charset=utf-8'),
              ('app.js', '/app.js', 'text/javascript; charset=utf-8'), ('services.js', '/services.js', 'text/javascript; charset=utf-8')]
    lines = ['// Generated from web/. Do not edit or commit.', '#pragma once',
             '#include <cstddef>', '#include <cstdint>', 'namespace embedded_web {']
    entries = []
    for index, (filename, path, mime) in enumerate(assets):
        raw = (root/'web'/filename).read_bytes()
        if not raw:
            raise RuntimeError('Empty dashboard source: '+filename)
        compressed = gzip.compress(raw, compresslevel=9, mtime=0)
        name = 'asset_'+str(index)
        lines.append('static const std::uint8_t '+name+'[] = {')
        for offset in range(0, len(compressed), 24):
            lines.append(','.join(str(byte) for byte in compressed[offset:offset+24])+',')
        lines.append('};')
        entries.append('    {"'+path+'", "'+mime+'", '+name+', sizeof('+name+')},')
    lines += ['struct Asset { const char* path; const char* mime; const std::uint8_t* data; std::size_t length; };',
              'static const Asset assets[] = {', *entries, '};', '}  // namespace embedded_web', '']
    return '\n'.join(lines).encode('ascii')

def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--check', action='store_true')
    args = parser.parse_args()
    root = Path(__file__).resolve().parents[1]
    target = root/'.pio/generated/web_assets.h'
    expected = generate(root)
    if args.check:
        if not target.is_file() or target.read_bytes() != expected:
            raise SystemExit('Embedded assets are missing/stale. Run python tools/embed_web.py')
        print('PASS: embedded dashboard exactly matches editable web sources.')
        return
    target.parent.mkdir(parents=True, exist_ok=True)
    if not target.is_file() or target.read_bytes() != expected:
        target.write_bytes(expected)
    print('Embedded four local dashboard assets into ignored .pio/generated/web_assets.h')

if __name__ == '__main__':
    main()
