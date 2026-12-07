"""R7 host fixture: isolated files, SHA guard and overwrite guard (not native)."""
from pathlib import Path
import tempfile, subprocess, importlib.util
path=Path(__file__).resolve().parents[1]/"tools/prepare_r7_native_workspace.py"
spec=importlib.util.spec_from_file_location("r7",path)
m=importlib.util.module_from_spec(spec);spec.loader.exec_module(m)
with tempfile.TemporaryDirectory() as tmp:
    d=Path(tmp)
    repo=d/"repo";nuttx=d/"nuttx";apps=d/"apps"
    for x in (repo,nuttx,apps): x.mkdir()
    app=repo/"nuttx_bsd_singleuser/nuttx_app";app.mkdir(parents=True)
    (app/"CMakeLists.txt").write_text("# fixture\n")
    (app/"Kconfig").write_text("# fixture\n")
    base=nuttx/"boards/risc-v/esp32p4/esp32p4-tab5/configs/nsh/defconfig"
    base.parent.mkdir(parents=True)
    original='CONFIG_ESPRESSIF_SPIRAM=y\nCONFIG_INIT_ENTRYPOINT="init_main"\nCONFIG_SYSTEM_NXINIT=y\nCONFIG_ETC_ROMFS=y\n'
    base.write_text(original)
    for x in (nuttx,apps):
        subprocess.run(["git","-C",str(x),"init","-q"],check=True)
        subprocess.run(["git","-C",str(x),"-c","user.name=Test","-c",
          "user.email=test@example.org","commit","--allow-empty","-qm","fixture"],check=True)
    m.NUTTX_SHA=subprocess.check_output(["git","-C",str(nuttx),"rev-parse","HEAD"],text=True).strip()
    m.APPS_SHA=subprocess.check_output(["git","-C",str(apps),"rev-parse","HEAD"],text=True).strip()
    m.prepare(repo,nuttx,apps)
    generated=base.parent.parent/"bsd_singleuser/defconfig"
    assert generated.read_text().count("# CONFIG_ETC_ROMFS is not set") == 1
    assert "CONFIG_ETC_ROMFS=y" not in generated.read_text()
    for k,v in m.NEEDED.items():
        expected = "# "+k+" is not set" if v == "n" else k+"="+v
        assert generated.read_text().count(expected)==1, expected
    assert 'CONFIG_INIT_ENTRYPOINT="init_main"' not in generated.read_text()
    assert "CONFIG_SYSTEM_NXINIT=y" not in generated.read_text()
    assert base.read_text()==original
    assert (apps/"external/simhbsd").is_symlink()
    try: m.prepare(repo,nuttx,apps);raise AssertionError("overwrite allowed")
    except FileExistsError: pass
    m.NUTTX_SHA="0"*40
    try: m.prepare(repo,nuttx,apps);raise AssertionError("SHA drift allowed")
    except RuntimeError: pass
print("PASS R7 SHA-pinned isolated workspace fixture")
