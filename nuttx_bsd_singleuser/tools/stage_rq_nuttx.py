#!/usr/bin/env python3
"""Stage ONLY an adapted RQ translation unit for the independent NuttX port.

Original R80 source must match SHA-256. Fail closed on any source/API drift.
Does not compile, flash, or write to SD. Does not modify source authority.
"""
from __future__ import annotations
import argparse
import hashlib
from pathlib import Path

EXPECTED_SHA = '1031505f5cad03d78b9618d97a0e3b927622c8e3d1d91a1a1b3166d15c8efcb3'
VENDOR = Path('firmware/r80_fix28/full_project/project/main/simhp4_pdp11_rq_esp_v12f.c')

def stage(repo: Path, destination: Path) -> None:
    raw = (repo / VENDOR).read_bytes()
    canonical = raw.replace(b'\r\n', b'\n')
    if hashlib.sha256(canonical).hexdigest() != EXPECTED_SHA:
        raise ValueError('PINNED_RQ_SOURCE_SHA_MISMATCH: no NuttX staging')
    text = canonical.decode('utf-8')
    # Include new virtual backend *after* all standard SIMH include statements;
    # our names are intentionally unique, not macro-replacements globally.
    anchor = '#include "pdp11_mscp.h"'
    if text.count(anchor) != 1:
        raise ValueError('RQ include anchor changed')
    text = text.replace(anchor, anchor + '\n#include "bsd_rq0_nuttx.h"', 1)
    methods = {
        'sim_disk_rdsect_a (uptr,': ('bsd_rq0_rdsect_a (uptr,', 1),
        'sim_disk_wrsect_a (uptr,': ('bsd_rq0_wrsect_a (uptr,', 2),
        'sim_disk_isavailable (uptr)': ('bsd_rq0_isavailable (uptr)', 2),
        'sim_disk_reset (uptr)': ('bsd_rq0_reset (uptr)', 1),
        'sim_disk_unload (uptr)': ('bsd_rq0_unload (uptr)', 1),
        'sim_disk_perror (uptr,': ('bsd_rq0_perror (uptr,', 1),
        'sim_disk_clearerr (uptr)': ('bsd_rq0_clearerr (uptr)', 1),
    }
    for old,(new,count) in methods.items():
        if text.count(old) != count:
            raise ValueError('RQ call count changed: '+old)
        text = text.replace(old,new)
    attach = 'r = sim_disk_attach_ex (uptr, cptr, RQ_NUMBY, sizeof (uint16), dontchangecapac, DBG_DSK,'
    if text.count(attach) != 1: raise ValueError('RQ attach anchor changed')
    text = text.replace(attach, '''if (uptr == &rq_unit[0]) {
    r = bsd_rq0_attach(uptr, cptr);
    if (r != SCPE_OK) return r;
    if ((cp->csta == CST_UP) && bsd_rq0_isavailable(uptr))
        uptr->flags |= UNIT_ATP;
    return SCPE_OK;
    }
''' + attach, 1)
    detach = 'r = sim_disk_detach (uptr);'
    if text.count(detach) != 1: raise ValueError('RQ detach anchor changed')
    text = text.replace(detach, 'r = (uptr == &rq_unit[0]) ? bsd_rq0_detach(uptr) : sim_disk_detach(uptr);',1)
    if text.count('bsd_rq0_rdsect_a (uptr,') != 1 or text.count('bsd_rq0_wrsect_a (uptr,') != 2:
        raise ValueError('RQ patch invariants failed')
    if destination.exists():
        raise FileExistsError('refusing to overwrite staged source: '+str(destination))
    destination.parent.mkdir(parents=True, exist_ok=True)
    destination.write_text(text, encoding='utf-8', newline='\n')
    print('PASS pinned R80 RQ0->NuttX read-only base + RAM-COW shim, original untouched')

if __name__ == '__main__':
    ap=argparse.ArgumentParser();ap.add_argument('--repo',type=Path,required=True)
    ap.add_argument('--output',type=Path,required=True)
    args=ap.parse_args();stage(args.repo,args.output)
