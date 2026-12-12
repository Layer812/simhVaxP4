#!/usr/bin/env python3
"""Strictly stage the R80 SIMH VAX CPU/console for the isolated NuttX port.

Never overwrite an original, run IDF/NuttX builds, flash, or touch SD media.
All required historical source hashes are checked against the published import
manifest AND against literal expected values before staging.
"""
from __future__ import annotations
import argparse
import hashlib
import json
import os
import shutil
import tempfile
from pathlib import Path
import re

HERE = Path(__file__).resolve().parent
ORIGIN = Path('firmware/r80_fix28/full_project')
PINNED = {
 'project/main/simhp4_vax630_cpu_esp_v14k.c': 'b3562f47b5ac459acdc831148c9ccfb5c5e351f77786e58291897d8f4f5ba150',
 'project/main/simhp4_vax630_sysdev_esp_r14h.c': 'b0a6b7b48afabab3ef774a41431eaf91962479cec554442f628ad49c5eb953ab',
 'project/main/simhp4_vax630_io_esp_r14e.c': 'a3d183c82b70ca7cf265d59fa02b3181ee9bdb0676940cbd79d72474b764f60b',
 'project/main/simhp4_vax630_v12_syslist_rq_v13_boot.c': '143a7211448725794a7d8af029293ee8ff5a87331cb19a1a610468255d03d989',
 'third_party/simh_vax630_87eb/sim_console.c': '9778ab0c09634852d96498587307829d6dad2cf021fc2c0265bda9a6fffda1e8',
 'third_party/simh_vax630_87eb/VAX/vax630_stddev.c': '37abecd586007082c14a172d7ab34c4f38faf17230433b125a4e206d49acd7b2',
 'project/main/simhp4_pdp11_rq_esp_v12f.c': '1031505f5cad03d78b9618d97a0e3b927622c8e3d1d91a1a1b3166d15c8efcb3',
 'project/main/CMakeLists.txt': '0983f588a369f171207f90ebd1c126c2c9dff5dc0a008994aaffe217cd8ba215',
}


def unique_replace(text: str, before: str, after: str, expected: int = 1) -> str:
    actual = text.count(before)
    if actual != expected:
        raise ValueError(f'VERIFIED_NATIVE_PORT_ANCHOR_MISMATCH expected={expected} got={actual}: {before[:100]!r}')
    return text.replace(before, after)


def patch_cpu(text: str) -> str:
    text = unique_replace(text, '#include "esp_timer.h"', '#include "bsd_vax_monotonic.h"', 2)
    # The event/clock statistics are host-only; keep event ordering and CPU
    # guest instructions unchanged. OS time is monotonic, not guest virtual.
    if text.count('esp_timer_get_time()') < 2:
        raise ValueError('R80 CPU clock call pattern changed')
    text = text.replace('esp_timer_get_time()', 'bsd_vax_monotonic_us()')
    if 'esp_timer.h' in text or 'esp_timer_get_time()' in text:
        raise ValueError('ESP32 timer dependency remains')
    if text.count('t_stat sim_instr (void)') != 1:
        raise ValueError('R80 CPU interpreter root changed')
    # KA630 INITMEMSIZE is 16 MiB. Native NuttX must never silently
    # allocate this guest RAM through ordinary internal-RAM calloc.
    # CPU SET MEM temporarily requires two live allocations.
    text = unique_replace(
        text,
        '    M = (uint32 *) calloc (((uint32) MEMSIZE) >> 2, sizeof (uint32));',
        '    M = (uint32 *) bsd_vax_guest_ram_calloc(((uint32) MEMSIZE) >> 2, sizeof (uint32));')
    text = unique_replace(
        text,
        'nM = (uint32 *) calloc (uval >> 2, sizeof (uint32));',
        'nM = (uint32 *) bsd_vax_guest_ram_calloc(uval >> 2, sizeof (uint32));')
    text = unique_replace(text, 'free (M);', '(void)bsd_vax_guest_ram_free(M);')
    # Insertion under existing two header lines is harmless and guarded by
    # the same unique source anchors as the R80 CPU port.
    text = unique_replace(text, '#include "bsd_vax_monotonic.h"',
                          '#include "bsd_vax_monotonic.h"\n#include "bsd_vax_guest_ram.h"', 2)
    if text.count('bsd_vax_guest_ram_calloc(') != 2:
        raise ValueError('R80 guest RAM allocation paths changed')
    return text


def patch_console(text: str) -> str:
    # R19: R18 ELF RA=0x40006b04 is uart_tcdrain's indirect call
    # through USB serial ops->txempty (NULL in the pinned driver).
    # NuttX TCSETS updates software termios without draining/flushing.
    # Preserve real tcsetattr, nonblocking flags, errors and restoration.
    tty_action = '''#if !defined (__ANDROID_API__) || (__ANDROID_API__ < 26)
#define TCSETATTR_ACTION TCSAFLUSH
#else
#define TCSETATTR_ACTION TCSANOW
#endif'''
    tty_nuttx = '''#if defined(CONFIG_SIMHP4_NUTTX_VAX)
#define TCSETATTR_ACTION TCSANOW /* R19 USB console: no unsupported tx drain */
#elif !defined (__ANDROID_API__) || (__ANDROID_API__ < 26)
#define TCSETATTR_ACTION TCSAFLUSH
#else
#define TCSETATTR_ACTION TCSANOW
#endif'''
    text = unique_replace(text, tty_action, tty_nuttx)
    # R21: USB terminal Backspace is ASCII BS, Quasijarus erase is DEL.
    # Convert only real local input; keep the ROM FIFO and control codes.
    bs_anchor = '    if (c == SCPE_STOP) {                                   /* ^E */'
    bs_nuttx = '''#if defined(CONFIG_SIMHP4_NUTTX_VAX)
    if (c == (SCPE_KFLAG | 010)) c = SCPE_KFLAG | 0177;
#endif
    if (c == SCPE_STOP) {                                   /* ^E */'''
    text = unique_replace(text, bs_anchor, bs_nuttx)
    anchor = '''if (sim_send_poll_data (&sim_con_send, &c))                 /* injected input characters available? */
    return c;
if (!sim_rem_master_mode) {'''
    replacement = '''if (sim_send_poll_data (&sim_con_send, &c))                 /* injected input characters available? */
    return c;
#if defined(CONFIG_SIMHP4_NUTTX_VAX)
    /* Only the NuttX build uses the FIFO. Preserve the stock SIMH
     * parser/TTY/IRQ path, consume at most one byte per guest poll,
     * and ACK only on actual consumption (not on enqueue).
     * Manual input is gated until every fixed ROM boot byte is consumed. */
    {
    uint8_t key = 0;
    int got = bsd_vax_keyboard_dequeue(&key);
    if (got > 0) return ((t_stat)key | SCPE_KFLAG);
    if (got < 0) return SCPE_TTYERR;
    size_t boot_len = 0;
    (void)bsd_singleuser_boot_command(&boot_len);
    if (simhp4_vax_keyboard_dequeue_count() < boot_len) return SCPE_OK;
    /* Physical keyboard input follows actual boot FIFO. */
#if defined(SIMHP4_USB_HOST)
    int usbkey = bsd_usb_keyboard_getc();
    if (usbkey >= 0) return (t_stat)usbkey | SCPE_KFLAG;
#endif
    /* A164 input follows the actual boot FIFO; no host input injection before it. */
    int a164 = bsd_a164_getc();
    if (a164 >= 0) return (t_stat)a164 | SCPE_KFLAG;
    /* After ROM injection, fall through to the stock POSIX TTY path. */
    }
#endif
if (!sim_rem_master_mode) {'''
    text = unique_replace(text, anchor, replacement)
    header = '#include "bsd_vax_keyboard_nuttx.h"\n#include "bsd_singleuser_boot.h"\n'
    # No need to guess the SIMH header include location: inject immediately
    # before the unique public function, after all original header directives.
    call = 't_stat sim_poll_kbd (void)\n{'
    text = unique_replace(text, call, '#if defined(CONFIG_SIMHP4_NUTTX_VAX)\n' + header + '#endif\n\n' + call)
    # R22: mirror actual POSIX console bytes, without replacing USB output.
    out_anchor = '''c = out;
if (write (1, &c, 1)) {};
return SCPE_OK;'''
    out_nuttx = '''c = out;
if (write (1, &c, 1)) {};
#if defined(CONFIG_SIMHP4_NUTTX_VAX)
bsd_lcd_terminal_putc((unsigned char)c);
#endif
return SCPE_OK;'''
    text = unique_replace(text, out_anchor, out_nuttx)
    text = unique_replace(text, '#include "bsd_singleuser_boot.h"\n',
                          '#include "bsd_singleuser_boot.h"\n#include "bsd_lcd_terminal.h"\n#include "bsd_a164_keyboard.h"\n#if defined(SIMHP4_USB_HOST)\n#include "bsd_usb_keyboard.h"\n#endif\n')
    return text


def patch_stddev(text: str) -> str:
    # R20: the pinned Quasijarus disk's vax.ini explicitly requires
    # SET TTI 7B and SET TTO 7B. Apply only to the generated NuttX TU.
    text = unique_replace(text, 'UNIT tti_unit = { UDATA (&tti_svc, UNIT_IDLE|TT_MODE_8B, 0), TMLN_SPD_9600_BPS };',
                          'UNIT tti_unit = { UDATA (&tti_svc, UNIT_IDLE|TT_MODE_7B, 0), TMLN_SPD_9600_BPS };')
    text = unique_replace(text, 'UNIT tto_unit = { UDATA (&tto_svc, TT_MODE_8B, 0), SERIAL_OUT_WAIT };',
                          'UNIT tto_unit = { UDATA (&tto_svc, TT_MODE_7B, 0), SERIAL_OUT_WAIT };')
    anchor = '''if (data & CSR_DONE)                                    /* Interrupt Acked? */
    #if defined(ESP_PLATFORM)'''
    replacement = '''if (data & CSR_DONE)                                    /* Interrupt Acked? */
    #if defined(ESP_PLATFORM) || defined(CONFIG_SIMHP4_NUTTX_VAX)'''
    return unique_replace(text, anchor, replacement)


def patch_syslist(text: str) -> str:
    first = 'DEVICE *sim_devices[13] = {'
    last = 't_stat sim_load (FILE *fileref, CONST char *cptr, CONST char *fnam, int flag)'
    if text.count(first) != 1 or text.count(last) != 1:
        raise ValueError('R80 machine list anchors changed')
    a = text.index(first)
    b = text.index(last)
    if b <= a or text[a:b].count('void simhp4_v13_activate_boot_devices') != 1:
        raise ValueError('R80 V13 device activation shape changed')
    # No xq networking during first real NuttX single-user bootstrap. This
    # removes R79 XQ autobinding from a new *generated* NuttX-only TU; it
    # never rewrites the production R80 source or its protected XQ fix.
    replacement = '''/* NuttX/Core0: the complete KA630 minimal boot list is installed at
 * initial SIMH device enumeration. RQ0 alone uses immutable SD+RAM-COW.
 * XQ/C6 deliberately excluded until the first real BSD shell succeeds. */
DEVICE *sim_devices[12] = {
    &cpu_dev, &tlb_dev, &rom_dev, &nvr_dev, &wtc_dev, &sysd_dev,
    &qba_dev, &clk_dev, &tti_dev, &tto_dev, &rq_dev, NULL
};

'''
    text = text[:a] + replacement + text[b:]
    return text


def source_manifest(root: Path) -> dict:
    p = root / ORIGIN / 'SOURCE_IMPORT_MANIFEST.json'
    manifest = json.loads(p.read_text(encoding='utf-8'))
    raw = {e['path']:e for e in manifest['included']}
    for name,sha in PINNED.items():
        if name not in raw or raw[name]['sha256'] != sha:
            raise ValueError('PUBLISHED_R80_ORIGINAL_MANIFEST_CHANGED: '+name)
    return raw


def read_verified(root: Path, path: str, entries: dict) -> str:
    if path not in PINNED:
        raise ValueError('not pinned: '+path)
    source = (root / ORIGIN / path)
    raw = source.read_bytes()
    item=entries[path]
    if len(raw)!=item['bytes'] or hashlib.sha256(raw).hexdigest()!=PINNED[path]:
        # Nested Git text=auto sometimes causes exactly LF->CRLF checkout;
        # source_completion_gate.py verifies a Git blob first. This tool
        # additionally requires its canonical bytes to match the import SHA.
        normalized=raw.replace(b'\r\n', b'\n')
        if len(normalized)!=item['bytes'] or hashlib.sha256(normalized).hexdigest()!=PINNED[path]:
            raise ValueError('R80_SOURCE_SHA256_CHANGED: '+path)
        raw=normalized
    return raw.decode('utf-8').replace('\r\n','\n')


def native_closure(root: Path, out: Path, entries: dict, logical_output: Path | None = None) -> list[str]:
    """Resolve the REAL 47-source R80 link surface, not a guessed source set.

    ESP-only host wrappers must not be compiled in NuttX. Generated TUs are
    substituted exactly once for their originals; the remaining VAX/MMU/QBA
    and SIMH sources are used unchanged. NuttX include/compiler integration
    is a distinct step: this is a build INPUT manifest, not a link PASS.
    """
    cmake=read_verified(root,'project/main/CMakeLists.txt',entries)
    logical_output = logical_output or out
    modules=[]
    for block in ('VAX630_MACHINE','VAX630_SIMCORE'):
        match=re.search(r'^set\('+block+r'\s*\n([\s\S]*?)\n\)', cmake, re.M)
        if not match:
            raise ValueError('R80_CMAKE_SOURCE_CLOSURE_CHANGED: '+block)
        lines=[x.strip().strip('"') for x in match.group(1).splitlines() if x.strip()]
        if (len(lines)!=32 if block=='VAX630_MACHINE' else len(lines)!=15):
            raise ValueError('R80_CMAKE_SOURCE_COUNT_CHANGED: '+block)
        modules.extend(lines)
    assert len(modules)==47
    substitutions={
      '${CMAKE_CURRENT_LIST_DIR}/simhp4_vax630_cpu_esp_v14k.c':'vax_cpu_nuttx.c',
      '${SIMH}/VAX/vax630_stddev.c':'vax630_stddev_nuttx.c',
      '${CMAKE_CURRENT_LIST_DIR}/simhp4_vax630_v12_syslist_rq_v13_boot.c':'vax_syslist_nuttx.c',
      '${CMAKE_CURRENT_LIST_DIR}/simhp4_pdp11_rq_esp_v12f.c':'rq_nuttx.c',
      'simhp4_sim_console_esp_v14c.c':'sim_console_nuttx.c',
      # Host platform replacement is a NEW NuttX-only source, not the old
      # ESP-IDF (ESP_PLATFORM-only) POSIX shim.
      '${CMAKE_CURRENT_LIST_DIR}/simhp4_vax630_scp_posix_esp_v12e.c':'bsd_nuttx_scp_spawn.c',
      '${PORT}/simhp4_vax630_sim_sock_esp.c':'bsd_nuttx_sock_disabled.c',
      '${PORT}/simhp4_vax630_sim_timer_esp_v11d.c':'${SIMH}/sim_timer.c',
    }
    if not all(modules.count(k)==1 for k in substitutions):
        raise ValueError('R80_CMAKE_EXPECTED_SOURCE_REPLACEMENT_MISSING')
    modules=[substitutions.get(x,x) for x in modules]
    sources=[]
    simh=root/ORIGIN/'third_party'/'simh_vax630_87eb'
    main=root/ORIGIN/'project'/'main'
    for name in modules:
        if name.startswith('${SIMH}/'):
            path=simh/name[len('${SIMH}/'):]
        elif name.startswith('${CMAKE_CURRENT_LIST_DIR}/'):
            path=main/name[len('${CMAKE_CURRENT_LIST_DIR}/'):]
        elif name.startswith('${PORT}/'):
            path=root/ORIGIN/'components'/'simh_pdp7_probe'/name[len('${PORT}/'):]
        elif name in ('bsd_nuttx_scp_spawn.c','bsd_nuttx_sock_disabled.c'):
            path=root/'nuttx_bsd_singleuser'/'src'/name
        else:
            path=out/name
        if not path.is_file():
            raise FileNotFoundError('NUTTX_CLOSURE_SOURCE_MISSING: '+str(path))
        # Native linkage can only use unchanged originals. The replacement
        # patcher pinned the altered TUs separately; check every remaining
        # vendor TU against the original SHA256 manifest too.
        try:
            relative=path.relative_to(root/ORIGIN).as_posix()
        except ValueError:
            relative=None  # our new generated or NuttX-only sources
        if relative is not None:
            item=entries.get(relative)
            if not item:
                raise ValueError('NUTTX_CLOSURE_SOURCE_NOT_PINNED: '+relative)
            raw=path.read_bytes()
            if len(raw)!=item['bytes'] or hashlib.sha256(raw).hexdigest()!=item['sha256']:
                normalized=raw.replace(b'\r\n', b'\n')
                if len(normalized)!=item['bytes'] or hashlib.sha256(normalized).hexdigest()!=item['sha256']:
                    raise ValueError('NUTTX_CLOSURE_SOURCE_SHA256_CHANGED: '+relative)
        logical_path = logical_output/path.name if path.parent == out else path
        sources.append(logical_path.as_posix())
    if len(sources)!=47 or len(set(sources))!=47:
        raise ValueError('NUTTX_CLOSURE_DUPLICATE_OR_MISSING_SOURCE')
    cmake_output=(
        '# Isolated native NuttX VAX input list; not a successful link.\n'
        '# 32 machine + 15 SIMH runtime TUs from SHA-pinned R80 project.\n'
        'set(SIMHP4_NUTTX_VAX_SOURCES\n'+''.join('  "'+p+'"\n' for p in sources)+')\n'
        'set(SIMHP4_NUTTX_VAX_INCLUDE_DIRS\n'
        '  "'+simh.as_posix()+'"\n'
        '  "'+(simh/'VAX').as_posix()+'"\n'
        '  "'+(simh/'PDP11').as_posix()+'"\n'
        '  "'+(root/'nuttx_bsd_singleuser'/'src').as_posix()+'"\n'
        '  "'+logical_output.as_posix()+'"\n)\n'
        '# Core definitions: VM_VAX VAX_630 USE_INT64 USE_ADDR64\n'
        '# USE_SIM_CARD=1 USE_SIM_IMD=1 RQ_NUMCT=1 CONFIG_SIMHP4_NUTTX_VAX=1\n'
    )
    (out/'NUTTX_VAX_SOURCE_CLOSURE.cmake').write_text(cmake_output,encoding='utf-8')
    return sources

def stage(root: Path, out: Path) -> dict:
    if out.exists():
        raise FileExistsError('refuse to overwrite stage: '+str(out))
    manifest=source_manifest(root)
    mapping={
      'project/main/simhp4_vax630_cpu_esp_v14k.c':('vax_cpu_nuttx.c',patch_cpu),
      'third_party/simh_vax630_87eb/sim_console.c':('sim_console_nuttx.c',patch_console),
      'third_party/simh_vax630_87eb/VAX/vax630_stddev.c':('vax630_stddev_nuttx.c',patch_stddev),
      'project/main/simhp4_vax630_v12_syslist_rq_v13_boot.c':('vax_syslist_nuttx.c',patch_syslist),
    }
    staged = {}
    # Preflight ALL anchors, hashes and required unmodified R80 QBA files
    # before writing anything (so no partially staged source tree).
    for path in PINNED:
        original=read_verified(root,path,manifest)
        if path in mapping:
            filename, fn=mapping[path]
            staged[filename]=fn(original)
    if len(staged)!=4:
        raise ValueError('native VAX source closure incomplete')
    from importlib.util import spec_from_file_location, module_from_spec
    modpath = HERE / 'stage_rq_nuttx.py'
    if not modpath.is_file():
        raise FileNotFoundError('needs exact stage_rq_nuttx.py from same tools folder')
    # Verify all RQ anchors in a scratch staging dir first: no mutations
    # of the original checkout and no output if a RQ pin fails.
    import tempfile
    with tempfile.TemporaryDirectory(prefix='simhp4_rq_pin_') as tmp:
        spec=spec_from_file_location('rq_stage_exact',modpath)
        mod=module_from_spec(spec)
        spec.loader.exec_module(mod)
        dest=Path(tmp)/'rq_nuttx.c'
        mod.stage(root,dest)
        staged['rq_nuttx.c']=dest.read_text(encoding='utf-8')
    out.parent.mkdir(parents=True,exist_ok=True)
    scratch=Path(tempfile.mkdtemp(prefix='simhp4_nuttx_stage_',dir=str(out.parent)))
    try:
        for filename,content in staged.items():
            (scratch/filename).write_text(content,encoding='utf-8',newline='\n')
        # Validate full 47-source closure before publishing *any* output.
        sources=native_closure(root,scratch,manifest,logical_output=out)
        result={'status':'NATIVE_SOURCE_STAGE_ONLY_NOT_COMPILED',
                'originals_sha256':{k:PINNED[k] for k in PINNED},
                'generated':{k:{'bytes':len(v.encode('utf-8')),
                    'sha256':hashlib.sha256(v.encode('utf-8')).hexdigest()}
                    for k,v in staged.items()},
                'NuttX_macro':'CONFIG_SIMHP4_NUTTX_VAX',
                'important':'Only generated source; no full NuttX build/guest boot certified.',
                'full_vax_source_closure':sources}
        (scratch/'NATIVE_SOURCE_STAGE_MANIFEST.json').write_text(
            json.dumps(result,ensure_ascii=False,indent=2)+'\n',encoding='utf-8')
        if out.exists():
            raise FileExistsError('refuse to replace stage: '+str(out))
        scratch.rename(out)
    finally:
        if scratch.exists():
            shutil.rmtree(scratch)
    return result


def main() -> None:
    p=argparse.ArgumentParser()
    p.add_argument('--repo',type=Path,required=True)
    p.add_argument('--output',type=Path,required=True)
    args=p.parse_args()
    x=stage(args.repo.resolve(), args.output.resolve())
    print('PASS pinned R80 VAX CPU/QBA, KA630, console TTI and RQ0 source staging; NO BUILD / NO FLASH')
    print('Generated:', ', '.join(x['generated']))

if __name__=='__main__': main()
