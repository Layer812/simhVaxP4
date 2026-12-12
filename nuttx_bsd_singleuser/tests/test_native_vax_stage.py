"""Native source staging policy; no SDL, NuttX build or SD access."""
import importlib.util
import tempfile
from pathlib import Path
import hashlib
import json
import os
import re
import sys

sys.dont_write_bytecode=True
TOOL=Path(__file__).resolve().parents[1]/'tools'/'stage_native_vax.py'
spec=importlib.util.spec_from_file_location('vax_native_stage_test',TOOL)
m=importlib.util.module_from_spec(spec)
spec.loader.exec_module(m)

def should_fail(fn, fragment):
    try:
        fn()
    except (ValueError, FileExistsError, FileNotFoundError) as exc:
        assert fragment in str(exc), (str(exc),fragment)
    else:
        raise AssertionError('unsafe operation did not fail: '+fragment)

cpu='''#include "esp_timer.h"
#if defined(ESP_PLATFORM)
#include "freertos/FreeRTOS.h"
#endif
#include "esp_timer.h"
t_stat sim_instr (void) {}
void probe() { esp_timer_get_time(); esp_timer_get_time(); }
void allocate_guest() {
    M = (uint32 *) calloc (((uint32) MEMSIZE) >> 2, sizeof (uint32));
    nM = (uint32 *) calloc (uval >> 2, sizeof (uint32));
    free (M);
}
'''
a=m.patch_cpu(cpu)
assert a.count('bsd_vax_monotonic.h')==2 and 'esp_timer' not in a
assert 'sim_instr' in a and a.count('bsd_vax_monotonic_us()')==2
assert a.count('bsd_vax_guest_ram.h') == 2
assert a.count('bsd_vax_guest_ram_calloc(') == 2
assert a.count('bsd_vax_guest_ram_free(M)') == 1
assert '    M = (uint32 *) calloc' not in a
assert 'nM = (uint32 *) calloc' not in a
should_fail(lambda:m.patch_cpu(cpu.replace('free (M);','free (M + 0);')),
            'ANCHOR_MISMATCH')
should_fail(lambda:m.patch_cpu(cpu.replace('calloc (uval >> 2','calloc (uval >> 3')),
            'ANCHOR_MISMATCH')
should_fail(lambda:m.patch_cpu(cpu.replace('#include "esp_timer.h"','',1)), 'ANCHOR_MISMATCH')
should_fail(lambda:m.patch_cpu(cpu.replace('sim_instr (void)','sim_instr (int why)')), 'interpreter root')

console='''#if !defined (__ANDROID_API__) || (__ANDROID_API__ < 26)
#define TCSETATTR_ACTION TCSAFLUSH
#else
#define TCSETATTR_ACTION TCSANOW
#endif
t_stat sim_poll_kbd (void)
{
t_stat c;
if (sim_send_poll_data (&sim_con_send, &c))                 /* injected input characters available? */
    return c;
if (!sim_rem_master_mode) {
    if (c == SCPE_STOP) {                                   /* ^E */
        return SCPE_OK;
    }
    return SCPE_OK;
}
}
static t_stat sim_os_putchar (int32 out)
{
char c;
c = out;
if (write (1, &c, 1)) {};
return SCPE_OK;
}
'''
b=m.patch_console(console)
assert b.count('bsd_vax_keyboard_dequeue(&key)')==1
assert b.count('bsd_lcd_terminal_putc((unsigned char)c)') == 1
assert b.index('simhp4_vax_keyboard_dequeue_count() < boot_len') < b.index('bsd_usb_keyboard_getc()') < b.index('bsd_a164_getc()') < b.index('if (!sim_rem_master_mode)')
assert b.count('SCPE_KFLAG')==5 and b.count('CONFIG_SIMHP4_NUTTX_VAX')==5
assert 'if (c == (SCPE_KFLAG | 010)) c = SCPE_KFLAG | 0177;' in b
assert b.index('bsd_vax_keyboard_dequeue(&key)') < b.index('if (c == (SCPE_KFLAG | 010))') < b.index('if (c == SCPE_STOP)')
should_fail(lambda:m.patch_console(console.replace('if (c == SCPE_STOP)', 'if (c == SCPE_BREAK)')), 'ANCHOR_MISMATCH')
assert '#if defined(CONFIG_SIMHP4_NUTTX_VAX)\n#define TCSETATTR_ACTION TCSANOW' in b
assert '#elif !defined (__ANDROID_API__) || (__ANDROID_API__ < 26)\n#define TCSETATTR_ACTION TCSAFLUSH' in b
should_fail(lambda:m.patch_console(console.replace('TCSETATTR_ACTION TCSAFLUSH','TCSETATTR_ACTION TCSADRAIN')), 'ANCHOR_MISMATCH')
assert b.index('bsd_vax_keyboard_dequeue') < b.index('if (!sim_rem_master_mode)')
assert 'bsd_singleuser_boot_command(&boot_len)' in b
assert 'if (simhp4_vax_keyboard_dequeue_count() < boot_len) return SCPE_OK;' in b
assert 'if (got < 0) return SCPE_TTYERR;\n    return SCPE_OK;' not in b
should_fail(lambda:m.patch_console(console.replace('sim_send_poll_data','sim_send_data')), 'ANCHOR_MISMATCH')

stddev='''UNIT tti_unit = { UDATA (&tti_svc, UNIT_IDLE|TT_MODE_8B, 0), TMLN_SPD_9600_BPS };
UNIT tto_unit = { UDATA (&tto_svc, TT_MODE_8B, 0), SERIAL_OUT_WAIT };
if (data & CSR_DONE)                                    /* Interrupt Acked? */
    #if defined(ESP_PLATFORM)
    (void)0;
#else
    sim_rtcn_tick_ack(20,TMR_CLK);
#endif
'''
c=m.patch_stddev(stddev)
assert 'defined(CONFIG_SIMHP4_NUTTX_VAX)' in c and 'sim_rtcn_tick_ack' in c
assert 'UNIT tti_unit = { UDATA (&tti_svc, UNIT_IDLE|TT_MODE_7B, 0), TMLN_SPD_9600_BPS };' in c
assert 'UNIT tto_unit = { UDATA (&tto_svc, TT_MODE_7B, 0), SERIAL_OUT_WAIT };' in c
assert 'TT_MODE_8B' not in c
should_fail(lambda:m.patch_stddev(stddev.replace('UNIT_IDLE|TT_MODE_8B','UNIT_IDLE|TT_MODE_7B')), 'ANCHOR_MISMATCH')
should_fail(lambda:m.patch_stddev(stddev.replace('ESP_PLATFORM','ESP_NEW')), 'ANCHOR_MISMATCH')

syslist='''char sim_name[] = "MicroVAX II (KA630)";
DEVICE *sim_devices[13] = { &cpu_dev, &rq_dev, NULL };
void simhp4_v13_activate_boot_devices(void)
{
  xq_dev.flags &= ~DEV_DIS;
  auto_config(NULL, 0);
}
t_stat sim_load (FILE *fileref, CONST char *cptr, CONST char *fnam, int flag)
{return SCPE_OK;}
'''
d=m.patch_syslist(syslist)
assert 'auto_config' not in d and 'xq_dev' not in d
assert 'DEVICE *sim_devices[12]' in d and '&rq_dev, NULL' in d
assert 'sim_load' in d and 'MicroVAX II' in d
should_fail(lambda:m.patch_syslist(syslist.replace('sim_devices[13]','sim_devices[5]')), 'anchors changed')

with tempfile.TemporaryDirectory() as x:
    root=Path(x)
    file=root/m.ORIGIN/'project/main/simhp4_vax630_cpu_esp_v14k.c'
    file.parent.mkdir(parents=True)
    file.write_bytes(b'foo\n')
    canonical=b'foo\n'
    original=m.PINNED['project/main/simhp4_vax630_cpu_esp_v14k.c']
    m.PINNED['project/main/simhp4_vax630_cpu_esp_v14k.c']=hashlib.sha256(canonical).hexdigest()
    fixture={'path':'project/main/simhp4_vax630_cpu_esp_v14k.c',
             'sha256':m.PINNED['project/main/simhp4_vax630_cpu_esp_v14k.c'],
             'bytes':len(canonical)}
    assert m.read_verified(root,fixture['path'],{fixture['path']:fixture})=='foo\n'
    file.write_bytes(b'foo\r\n')
    assert m.read_verified(root,fixture['path'],{fixture['path']:fixture})=='foo\n'
    file.write_bytes(b'fooCHANGED\r\n')
    should_fail(lambda:m.read_verified(root,fixture['path'],{fixture['path']:fixture}),'SHA256_CHANGED')
    m.PINNED['project/main/simhp4_vax630_cpu_esp_v14k.c']=original
    manifest_dir=root/m.ORIGIN
    manifest_dir.mkdir(parents=True,exist_ok=True)
    (manifest_dir/'SOURCE_IMPORT_MANIFEST.json').write_text(json.dumps({'included':[fixture]}))
    should_fail(lambda:m.source_manifest(root),'PUBLISHED_R80_ORIGINAL_MANIFEST_CHANGED')

print('PASS NuttX VAX source CPU/console/CLK/syslist transformation, exact anchors, checksum gates, no original file writes')

# Synthetic 32+15 translation-unit inventory. Original CMake format,
# substitute exact eight ESP-specific input paths, reject missing sources.
machine=[
'${CMAKE_CURRENT_LIST_DIR}/simhp4_vax630_cpu_esp_v14k.c',
'${SIMH}/VAX/vax_cpu1.c','${SIMH}/VAX/vax_fpa.c','${SIMH}/VAX/vax_cis.c',
'${SIMH}/VAX/vax_octa.c','${SIMH}/VAX/vax_cmode.c','${SIMH}/VAX/vax_mmu.c',
'${SIMH}/VAX/vax_sys.c','${SIMH}/VAX/vax_syscm.c','${SIMH}/VAX/vax_watch.c',
'${SIMH}/VAX/vax630_stddev.c',
'${CMAKE_CURRENT_LIST_DIR}/simhp4_vax630_sysdev_esp_r14h.c',
'${CMAKE_CURRENT_LIST_DIR}/simhp4_vax630_io_esp_r14e.c',
'${CMAKE_CURRENT_LIST_DIR}/simhp4_vax630_v12_syslist_rq_v13_boot.c',
'${SIMH}/VAX/vax_va.c','${SIMH}/VAX/vax_vc.c','${SIMH}/VAX/vax_lk.c',
'${SIMH}/VAX/vax_vs.c','${SIMH}/VAX/vax_2681.c','${SIMH}/VAX/vax_gpx.c',
'${SIMH}/PDP11/pdp11_rl.c',
'${CMAKE_CURRENT_LIST_DIR}/simhp4_pdp11_rq_esp_v12f.c',
'${SIMH}/PDP11/pdp11_ts.c','${SIMH}/PDP11/pdp11_dz.c',
'${SIMH}/PDP11/pdp11_lp.c','${SIMH}/PDP11/pdp11_tq.c',
'${SIMH}/PDP11/pdp11_xq.c','${SIMH}/PDP11/pdp11_vh.c',
'${SIMH}/PDP11/pdp11_cr.c','${SIMH}/PDP11/pdp11_td.c',
'${SIMH}/PDP11/pdp11_io_lib.c','${SIMH}/PDP11/pdp11_dup.c']
core=['${SIMH}/scp.c',
'${CMAKE_CURRENT_LIST_DIR}/simhp4_vax630_scp_posix_esp_v12e.c',
'${SIMH}/sim_card.c','simhp4_sim_console_esp_v14c.c',
'${SIMH}/sim_disk.c','${SIMH}/sim_ether.c','${SIMH}/sim_fio.c',
'${SIMH}/sim_imd.c','${SIMH}/sim_scsi.c','${SIMH}/sim_serial.c',
'${PORT}/simhp4_vax630_sim_sock_esp.c','${SIMH}/sim_tape.c',
'${PORT}/simhp4_vax630_sim_timer_esp_v11d.c','${SIMH}/sim_tmxr.c',
'${SIMH}/sim_video.c']
assert len(machine)==32 and len(core)==15
with tempfile.TemporaryDirectory(prefix='native_closure_contract_') as td:
    root=Path(td); out=root/'gen'
    out.mkdir()
    source=root/m.ORIGIN
    simh=source/'third_party/simh_vax630_87eb'
    main=source/'project/main'
    body=('set(VAX630_MACHINE\n'+'\n'.join('    "'+s+'"' for s in machine)+
          '\n)\nset(VAX630_SIMCORE\n'+
          '\n'.join('    "'+s+'"' for s in core)+'\n)\n')
    f=main/'CMakeLists.txt';f.parent.mkdir(parents=True)
    f.write_text(body)
    oldpin=m.PINNED['project/main/CMakeLists.txt']
    m.PINNED['project/main/CMakeLists.txt']=hashlib.sha256(body.encode()).hexdigest()
    record={'path':'project/main/CMakeLists.txt',
            'bytes':len(body.encode()),'sha256':m.PINNED['project/main/CMakeLists.txt']}
    replaced={
        '${CMAKE_CURRENT_LIST_DIR}/simhp4_vax630_cpu_esp_v14k.c':'vax_cpu_nuttx.c',
        '${SIMH}/VAX/vax630_stddev.c':'vax630_stddev_nuttx.c',
        '${CMAKE_CURRENT_LIST_DIR}/simhp4_vax630_v12_syslist_rq_v13_boot.c':'vax_syslist_nuttx.c',
        '${CMAKE_CURRENT_LIST_DIR}/simhp4_pdp11_rq_esp_v12f.c':'rq_nuttx.c',
        'simhp4_sim_console_esp_v14c.c':'sim_console_nuttx.c',
        '${CMAKE_CURRENT_LIST_DIR}/simhp4_vax630_scp_posix_esp_v12e.c':'bsd_nuttx_scp_spawn.c',
        '${PORT}/simhp4_vax630_sim_sock_esp.c':'bsd_nuttx_sock_disabled.c',
        '${PORT}/simhp4_vax630_sim_timer_esp_v11d.c':'${SIMH}/sim_timer.c'}
    records={record['path']:record}
    for item in machine+core:
        name=replaced.get(item,item)
        if name.startswith('${SIMH}/'):
            p=simh/name[8:]
        elif name.startswith('${CMAKE_CURRENT_LIST_DIR}/'):
            p=main/name[len('${CMAKE_CURRENT_LIST_DIR}/'):]
        elif name in ('bsd_nuttx_scp_spawn.c','bsd_nuttx_sock_disabled.c'):
            p=root/'nuttx_bsd_singleuser/src'/name
        else:
            p=out/name
        p.parent.mkdir(parents=True,exist_ok=True)
        p.write_text('/*fixture*/\n')
        try:
            relative=p.relative_to(source).as_posix()
        except ValueError:
            pass
        else:
            blob=p.read_bytes()
            records[relative]={'path':relative,'bytes':len(blob),
                                'sha256':hashlib.sha256(blob).hexdigest()}
    sources=m.native_closure(root,out,records)
    assert len(sources)==47 and len(set(sources))==47
    assert str(out/'vax_cpu_nuttx.c') in sources
    assert str(out/'rq_nuttx.c') in sources
    assert str(simh/'sim_timer.c') in sources
    assert str(root/'nuttx_bsd_singleuser/src/bsd_nuttx_sock_disabled.c') in sources
    assert str(simh/'sim_sock.c') not in sources
    assert not any('simhp4_sim_console_esp' in s for s in sources)
    assert 'CONFIG_SIMHP4_NUTTX_VAX=1' in (out/'NUTTX_VAX_SOURCE_CLOSURE.cmake').read_text()
    (simh/'VAX/vax_fpa.c').write_text('/*tampered*/\n')
    should_fail(lambda:m.native_closure(root,out,records),'NUTTX_CLOSURE_SOURCE_SHA256_CHANGED')
    (simh/'VAX/vax_cpu1.c').unlink()
    should_fail(lambda:m.native_closure(root,out,records),'NUTTX_CLOSURE_SOURCE_MISSING')
    m.PINNED['project/main/CMakeLists.txt']=oldpin
print('PASS original 32+15 VAX source closure, 8 targeted NuttX substitutions, fail closed on missing component')
