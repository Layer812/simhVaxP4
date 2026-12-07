"""Host-only exact patch and refusal regression."""
import importlib.util
from pathlib import Path
p = Path(__file__).resolve().parents[1] / "tools/prepare_r18_autoboot.py"
s = importlib.util.spec_from_file_location("r18", p)
m = importlib.util.module_from_spec(s)
s.loader.exec_module(m)
fixture = ("int nsh_session() {\n" + m.ANCHOR + "  for (;;) {}\n}\n").encode()
patched = m.patch(fixture, m.blob_sha(fixture)).decode()
assert patched.count('nsh_parse(vtbl, command)') == 1
assert patched.index('simhbsd_autoboot_attempted = true;') < patched.index('nsh_parse(vtbl, command)')
assert patched.index('nsh_parse(vtbl, command)') < patched.index('for (;;) {}')
assert 'login == NSH_LOGIN_LOCAL' in patched
assert 'NSH fallback' in patched
for data, pin in ((fixture, m.PIN), (fixture + fixture, m.blob_sha(fixture + fixture))):
    try:
        m.patch(data, pin)
    except ValueError:
        pass
    else:
        raise AssertionError("unsafe patch allowed")
print("PASS R18 once-only foreground autoboot source gate")
