"""Prepare a verified local Unicorn dependency; call inside the MSVC environment."""
import hashlib, json, re, subprocess, zipfile
from pathlib import Path
root=Path(__file__).resolve().parents[2]
meta=json.loads((root/'third_party/research/pypi-unicorn.json').read_text())
filename='unicorn-2.1.4-cp37-abi3-win_amd64.whl'
wheel=root/'third_party/downloads'/filename
expected=next(x['digests']['sha256'] for x in meta['urls'] if x['filename']==filename)
assert hashlib.sha256(wheel.read_bytes()).hexdigest()==expected,'Unicorn wheel hash mismatch'
library=root/'third_party/unicorn'
with zipfile.ZipFile(wheel) as archive:
    for name in archive.namelist():
        if name.startswith(('unicorn/include/','unicorn/lib/')) and not name.endswith('/'):
            relative=Path(name).relative_to('unicorn')
            assert '..' not in relative.parts
            target=library/relative
            if not target.exists():
                target.parent.mkdir(parents=True,exist_ok=True)
                target.write_bytes(archive.read(name))
    assert hashlib.sha256((library/'lib/unicorn.dll').read_bytes()).digest()==hashlib.sha256(archive.read('unicorn/lib/unicorn.dll')).digest(), 'Unicorn DLL differs from verified distribution'
source=root/'third_party/research/unicorn-source.zip'
with zipfile.ZipFile(source) as archive:
    for name in ('COPYING','COPYING.LGPL2','CREDITS.TXT'):
        destination=library/'licenses'/name
        destination.parent.mkdir(parents=True,exist_ok=True)
        destination.write_bytes(archive.read('unicorn-2.1.4/'+name))
# The wheel's unicorn.lib is STATIC. Generate an import library for its DLL.
definition=library/'lib/unicorn.def'
exports=subprocess.check_output(['dumpbin','/exports',str(library/'lib/unicorn.dll')],text=True,errors='replace')
names=re.findall(r'^\s+\d+\s+[0-9A-F]+\s+[0-9A-F]+\s+(uc_\w+)\s*$',exports,re.M)
assert len(names)>=40 and 'uc_emu_start' in names
definition.write_text('LIBRARY unicorn.dll\nEXPORTS\n'+'\n'.join(names)+'\n',encoding='ascii')
import_lib=library/'lib/unicorn_import.lib'
if not import_lib.exists() or import_lib.stat().st_mtime < (library/'lib/unicorn.dll').stat().st_mtime:
    subprocess.run(['lib','/nologo','/machine:x64',f'/def:{definition}',f'/out:{import_lib}'],check=True)
manifest={'version':'2.1.4','wheel':filename,'wheelSha256':expected,'libraryMode':'DLL via generated import library',
    'dllSha256':hashlib.sha256((library/'lib/unicorn.dll').read_bytes()).hexdigest(),
    'sourceSha256':hashlib.sha256(source.read_bytes()).hexdigest(),'sourceURL':'https://github.com/unicorn-engine/unicorn/tree/2.1.4'}
(library/'manifest.json').write_text(json.dumps(manifest,indent=2),encoding='utf8')
print('Unicorn 2.1.4: verified wheel and DLL import library ready')
