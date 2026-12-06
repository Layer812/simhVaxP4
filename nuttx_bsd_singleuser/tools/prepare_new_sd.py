#!/usr/bin/env python3
"""Prepare a pristine Quasijarus disk image OUTSIDE the SD card.

The image is SHA-256 pinned to the historical simhVaxP4 R5 verified baseline.
This never formats, enumerates drives, writes existing SD contents or flashes.
"""
from __future__ import annotations

import argparse
import hashlib
import lzma
import os
from pathlib import Path
import shutil
import sys
import tempfile
import urllib.request

BYTES = 622_932_480
SHA256 = '7b925c21dac0c166341b57a63d08c6ab564185d9d7af8b74443c35c63b5421db'
UPSTREAM_COMMIT = '1e1785f1933c5393890301eb354250a05c155b3f'
UPSTREAM_URL = ('https://raw.githubusercontent.com/narukeh/4.3BSD-Quasijarus/'
                + UPSTREAM_COMMIT + '/quasdisk.dsk.xz')
CHUNK = 1024 * 1024


def stage_image(source: Path, out_dir: Path, *, verify_only: bool = False) -> tuple[int, str]:
    """Stream a .xz or .dsk, with no overwrite and bounded decompressed bytes."""
    if not source.is_file() or source.is_symlink():
        raise ValueError('Source must be an ordinary existing .xz or .dsk file')
    if source.suffix.lower() not in ('.dsk', '.xz'):
        raise ValueError('Source file must have .dsk or .xz suffix')
    final = out_dir / 'QUASDISK.DSK'
    if final.exists() and not verify_only:
        raise FileExistsError('Refusing overwrite of existing ' + str(final))
    out_dir.mkdir(parents=True, exist_ok=True)
    if verify_only and not final.is_file():
        raise FileNotFoundError('No prepared QUASDISK.DSK to verify')
    inp = final if verify_only else source
    mode_xz = not verify_only and source.suffix.lower() == '.xz'
    fd = None
    tmp = None
    count = 0
    digest = hashlib.sha256()
    try:
        if not verify_only:
            fd, temp_name = tempfile.mkstemp(prefix='.quasdisk_part_', suffix='.tmp', dir=out_dir)
            tmp = Path(temp_name)
        with (lzma.open(inp, 'rb') if mode_xz else open(inp, 'rb')) as stream:
            with (os.fdopen(fd, 'wb') if fd is not None else open(os.devnull, 'wb')) as target:
                fd = None
                while True:
                    part = stream.read(CHUNK)
                    if not part:
                        break
                    count += len(part)
                    if count > BYTES:
                        raise ValueError('Image exceeds pinned disk size; refused')
                    digest.update(part)
                    if not verify_only:
                        target.write(part)
                if not verify_only:
                    target.flush()
                    os.fsync(target.fileno())
        actual = digest.hexdigest()
        if count != BYTES or actual != SHA256:
            raise ValueError(f'Disk identity mismatch: bytes={count}, sha256={actual}; '
                             f'expected bytes={BYTES}, sha256={SHA256}')
        if tmp is not None:
            # Fail-closed, exclusive publication; incomplete outputs are removed
            # if the copy or fsync fails. Existing user files are never opened
            # for writing or removed.
            created = False
            try:
                with open(final, 'xb') as output:
                    created = True
                    with open(tmp, 'rb') as original:
                        shutil.copyfileobj(original, output, CHUNK)
                    output.flush()
                    os.fsync(output.fileno())
            except BaseException:
                if created:
                    final.unlink(missing_ok=True)
                raise
        return count, actual
    finally:
        if fd is not None:
            os.close(fd)
        if tmp is not None:
            tmp.unlink(missing_ok=True)


def main(argv=None) -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    sources = parser.add_mutually_exclusive_group(required=False)
    sources.add_argument('--source', type=Path, help='Existing pristine quasdisk.dsk or quasdisk.dsk.xz')
    sources.add_argument('--download', action='store_true', help='Download pinned upstream .xz (requires network)')
    parser.add_argument('--output-dir', type=Path, default=Path.cwd() / 'NEW_SD_FILES',
                        help='Output staging directory on PC, NOT on the SD card')
    parser.add_argument('--verify-only', action='store_true', help='Verify existing output only')
    args = parser.parse_args(argv)
    if args.verify_only and (args.source or args.download):
        parser.error('--verify-only must not be combined with source/download')
    if not args.verify_only and not (args.source or args.download):
        parser.error('Choose --source or --download')
    print('R80 NuttX single-user: pristine disk preparation. NO FORMAT / NO FLASH / NO SD ACCESS')
    archive = None
    try:
        if args.download:
            args.output_dir.mkdir(parents=True, exist_ok=True)
            fd, path = tempfile.mkstemp(prefix='.quasijarus_download_', suffix='.xz', dir=args.output_dir)
            os.close(fd)
            archive = Path(path)
            print('Fetching from pinned upstream commit:', UPSTREAM_COMMIT)
            with urllib.request.urlopen(UPSTREAM_URL, timeout=90) as remote, open(archive, 'wb') as dst:
                compressed_bytes = 0
                while True:
                    part = remote.read(CHUNK)
                    if not part:
                        break
                    compressed_bytes += len(part)
                    if compressed_bytes > 150 * CHUNK:
                        raise ValueError('Compressed upstream image exceeded 150 MiB safety limit')
                    dst.write(part)
        source = args.source or archive or Path('')
        size, digest = stage_image(source, args.output_dir, verify_only=args.verify_only)
        print('PASS pristine 4.3BSD Quasijarus media:', size, 'bytes, SHA-256', digest)
        print('OUTPUT:', args.output_dir / 'QUASDISK.DSK')
        print('Target: FAT32 new SD root /mnt/QUASDISK.DSK (copy later only when user chooses)')
        return 0
    except (OSError, lzma.LZMAError, ValueError) as exc:
        print('STOP:', exc, file=sys.stderr)
        return 4
    finally:
        if archive is not None:
            archive.unlink(missing_ok=True)


if __name__ == '__main__':
    raise SystemExit(main())
