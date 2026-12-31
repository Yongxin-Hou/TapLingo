"""Run a copy of the installer in a disposable home with mock macOS tools."""
import os, pathlib, tempfile, subprocess, shutil
P=pathlib.Path
source=P(__file__).resolve().parent.parent
script=(source/"Install.command").read_text()
assert 'export PATH=/usr/bin:/bin:/usr/sbin:/sbin' in script
with tempfile.TemporaryDirectory(prefix="TapLingo test ") as root:
    folder=P(root)/"Downloads"/"TapLingo 0.2"
    tools=P(root)/"bin"
    home=P(root)/"test user"
    tools.mkdir()
    home.mkdir()
    folder.mkdir(parents=True)
    shutil.copytree(source/"Sources",folder/"Sources")
    shutil.copyfile(source/"Info.plist",folder/"Info.plist")
    script=script.replace('export PATH=/usr/bin:/bin:/usr/sbin:/sbin','export PATH="$MOCKS:/usr/bin:/bin"')
    script=script.replace('/usr/libexec/PlistBuddy','PlistBuddy')
    installer=folder/"Install.command"
    installer.write_text(script)
    def mock(name,body):
        tool=tools/name
        tool.write_text('#!/bin/bash\n'+body+'\n')
        tool.chmod(0o700)
    mock("uname","echo Darwin")
    mock("sw_vers","echo 27.3")
    mock("xcode-select","exit 0")
    mock("pgrep",'[ "$CASE" = running ]')
    mock("PlistBuddy",'cat "$3"')
    mock("plutil","exit 0")
    mock("mktemp",'if [ "$2" = -t ]; then exec /usr/bin/mktemp -d "$HOME/build-XXXXXXXX"; else exec /usr/bin/mktemp "$@"; fi')
    mock("codesign",'[ "$CASE" != codesign ]')
    mock("open",'[ "$CASE" != launch ]')
    mock("xcrun",r'''
if [ "$3" = "--find" ]; then exit 0; fi
if [ "$CASE" = build ]; then exit 1; fi
while [ "$1" != "-o" ]; do shift; done
printf '#!/bin/bash\n[ "$CASE" != selftest ]\n' > "$2"
chmod +x "$2"
''')
    dest=home/"Applications/TapLingo.app"
    for case in ("new","update","foreign","running","build","codesign","selftest","launch"):
        if dest.exists():
            shutil.rmtree(dest)
        if case!="new":
            (dest/"Contents").mkdir(parents=True)
            (dest/"Contents/Info.plist").write_text("anything" if case=="foreign" else "local.taplingo.reader")
            (dest/"original").write_text("untouched")
        result=subprocess.run(["/bin/bash",str(installer)],cwd=root,text=True,capture_output=True,
                env=dict(os.environ,MOCKS=str(tools),CASE=case,HOME=str(home)))
        success=case in ("new","update")
        assert (result.returncode==0)==success,(case,result.stdout,result.stderr)
        if success:
            assert (dest/"Contents/MacOS/TapLingo").is_file()
            if case=="update":
                assert len(list((home/"Library").rglob("TapLingo.app.saved/original")))==1
        else:
            assert (dest/"original").read_text()=="untouched"
        assert not list(home.glob("build-*"))
        print("Installer simulation passed:",case)
