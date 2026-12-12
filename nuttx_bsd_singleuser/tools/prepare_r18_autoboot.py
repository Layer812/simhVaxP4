#!/usr/bin/env python3
"""Patch only the pinned temporary NuttX apps checkout: one foreground BSD boot."""
import argparse
import hashlib
from pathlib import Path

PIN = "46ac1d1cfb24fffd0b059e0a1f4187877674005c"
REL = "nshlib/nsh_session.c"
ANCHOR = "  /* Then enter the command line parsing loop */\n"
INSERT = """  /* R18: run the same foreground builtin as a typed simhbsd command.
   * NSH is initialized and owns the console; builtin retains its configured
   * stack/priority and waits for exit. Never run concurrently with NSH input.
   * No script, SD write, retry loop or second guest. */
  static bool simhbsd_autoboot_attempted;
  if (login == NSH_LOGIN_LOCAL && !simhbsd_autoboot_attempted)
    {
      char command[] = "simhbsd";
      simhbsd_autoboot_attempted = true;
      nsh_output(vtbl, "R18_AUTOBOOT_SIMHBSD_BEGIN\\n");
      int bootret = nsh_parse(vtbl, command);
      nsh_output(vtbl, "R18_AUTOBOOT_SIMHBSD_RETURN %d; NSH fallback\\n",
                 bootret);
      nsh_update_prompt();
    }

"""

def blob_sha(data):
    return hashlib.sha1(b"blob " + str(len(data)).encode() + b"\0" + data).hexdigest()

def patch(data, expected=PIN):
    if blob_sha(data) != expected:
        raise ValueError("R18 pinned NSH session Git blob mismatch")
    text = data.decode("utf-8")
    if text.count(ANCHOR) != 1 or "R18_AUTOBOOT_SIMHBSD_BEGIN" in text:
        raise ValueError("R18 NSH session anchor mismatch")
    return text.replace(ANCHOR, INSERT + ANCHOR, 1).encode("utf-8")

def main():
    p = argparse.ArgumentParser()
    p.add_argument("--apps", type=Path, required=True)
    a = p.parse_args()
    f = a.apps / REL
    f.write_bytes(patch(f.read_bytes()))
    print("R18_PINNED_NSH_FOREGROUND_AUTOBOOT_ONCE_PASS")

if __name__ == "__main__":
    main()
