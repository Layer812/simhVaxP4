#!/usr/bin/env python3
"""Check source-patch anchors with synthetic fixture; production SHA stays pinned."""
import hashlib
import importlib.util
from pathlib import Path
import tempfile

ROOT=Path(__file__).resolve().parents[1]
SPEC=importlib.util.spec_from_file_location('stage_rq',ROOT/'tools/stage_rq_nuttx.py')
mod=importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(mod)
source='''#include "pdp11_mscp.h"
#define RQ_WPH(u) sim_disk_wrp (u)
UNIT rq_unit[6];
void rq_dummy(UNIT *uptr){
  sim_disk_rdsect_a (uptr, 0, 0, 0, 1, 0);
  sim_disk_wrsect_a (uptr, 0, 0, 0, 1, 0);
  sim_disk_wrsect_a (uptr, 0, 0, 0, 1, 0);
  sim_disk_isavailable (uptr);
  sim_disk_isavailable (uptr);
  sim_disk_reset (uptr);
  sim_disk_unload (uptr);
  sim_disk_perror (uptr, "failure");
  sim_disk_clearerr (uptr);
}
void rq_attach(UNIT *uptr){
  MSC *cp = 0;
  t_stat r=0;
  r = sim_disk_attach_ex (uptr, cptr, RQ_NUMBY, sizeof (uint16), dontchangecapac, DBG_DSK, 0, 0, 0, 0);
}
void rq_detach(UNIT *uptr){
  t_stat r = 0;
  r = sim_disk_detach (uptr);
}
'''
with tempfile.TemporaryDirectory(prefix='rq_patch_test_') as d:
    repo=Path(d)/'git'
    vendor=repo/mod.VENDOR
    vendor.parent.mkdir(parents=True)
    vendor.write_text(source,encoding='utf-8')
    saved=mod.EXPECTED_SHA
    mod.EXPECTED_SHA=hashlib.sha256(source.encode()).hexdigest()
    output=Path(d)/'staged/rq_nuttx.c'
    mod.stage(repo,output)
    staged=output.read_text('utf-8')
    assert 'bsd_rq0_rdsect_a' in staged
    assert staged.count('bsd_rq0_wrsect_a')==2
    assert 'bsd_rq0_detach' in staged and 'bsd_rq0_attach' in staged
    assert 'bsd_rq0_clearerr' in staged and 'bsd_rq0_perror' in staged
    assert 'bsd_rq0_isavailable' in staged and 'bsd_rq0_unload' in staged
    assert 'bsd_rq0_reset' in staged
    assert vendor.read_text('utf-8') == source
    try: mod.stage(repo,output)
    except FileExistsError: pass
    else: raise AssertionError('staged source overwritten')
    vendor.write_text(source.replace('sim_disk_unload (uptr)', 'sim_disk_unload (uptr) /* unexpected */'))
    try: mod.stage(repo,Path(d)/'other.c')
    except ValueError: pass
    else: raise AssertionError('modified source passed pin')
    mod.EXPECTED_SHA=saved
print('PASS RQ source stage: all existing SIMH disk methods mapped; pinned source and no-overwrite guards')
