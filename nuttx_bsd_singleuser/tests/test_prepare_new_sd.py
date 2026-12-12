#!/usr/bin/env python3
"""Host-only tests using tiny fixtures, never touching SD or network."""
import hashlib
import importlib.util
import lzma
import tempfile
from pathlib import Path
from unittest.mock import patch

SOURCE = Path(__file__).resolve().parents[1] / 'tools' / 'prepare_new_sd.py'
spec = importlib.util.spec_from_file_location('quasdisk_prepare', SOURCE)
mod = importlib.util.module_from_spec(spec)
spec.loader.exec_module(mod)

with tempfile.TemporaryDirectory() as tmp:
    base = Path(tmp)
    payload = b'SIMH_DISK_PLACEHOLDER' * 200 + bytes(range(256))
    pristine = base / 'quasdisk.dsk'
    pristine.write_bytes(payload)
    zipped = base / 'quasdisk.dsk.xz'
    zipped.write_bytes(lzma.compress(payload))
    with patch.object(mod, 'BYTES', len(payload)), patch.object(mod, 'SHA256', hashlib.sha256(payload).hexdigest()):
        n, h = mod.stage_image(zipped, base / 'new_card')
        assert n == len(payload)
        assert (base / 'new_card/QUASDISK.DSK').read_bytes() == payload
        assert mod.stage_image(pristine, base / 'new_card', verify_only=True)[1] == h
        try:
            mod.stage_image(pristine, base / 'new_card')
            raise AssertionError('Expected no-overwrite block')
        except FileExistsError:
            pass
        broken = base / 'broken.dsk'
        broken.write_bytes(payload[:-1] + b'!')
        try:
            mod.stage_image(broken, base / 'reject')
            raise AssertionError('Expected corrupted disk rejection')
        except ValueError:
            assert not (base / 'reject/QUASDISK.DSK').exists()
        extra = base / 'extra.dsk'
        extra.write_bytes(payload + b'!')
        try:
            mod.stage_image(extra, base / 'oversize')
            raise AssertionError('Expected oversized disk rejection')
        except ValueError:
            assert not (base / 'oversize/QUASDISK.DSK').exists()
        assert pristine.read_bytes() == payload
        assert zipped.read_bytes() == lzma.compress(payload)
        print('PASS: clean image, streaming xz, SHA verification, no overwrite, corrupted/oversize refused')
