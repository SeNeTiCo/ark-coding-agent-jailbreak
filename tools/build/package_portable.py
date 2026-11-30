"""Portable packaging by file copy, preserving the existing Release build settings."""
from pathlib import Path, PurePosixPath
import argparse,shutil,json,hashlib,tarfile,re
p=argparse.ArgumentParser();p.add_argument('--stage',required=True);p.add_argument('--dotnet-root',required=True);p.add_argument('--crt-dir',required=True);p.add_argument('--qt-sources',required=True);p.add_argument('--qt-kit',required=True);p.add_argument('--msvc-notices',required=True);p.add_argument('--helper-dir',help='Optional helper output built under an anonymous path');args=p.parse_args()
root=Path(__file__).resolve().parents[2];build=root/'build-release';stage=Path(args.stage).resolve()
helper=Path(args.helper_dir).resolve() if args.helper_dir else build/'kraken'
if stage.exists():p.error('Use a new staging folder; do not merge old outputs')
# Fail before creating a partial portable. Keep the exact tested runtime versions.
required=[root/'third_party/msvc-redist-list.txt',build/'ark-launcher.exe',helper/'ark-kraken-worker.exe',helper/'ark-kraken-worker.dll',
 helper/'ark-kraken-worker.deps.json',helper/'ark-kraken-worker.runtimeconfig.json',Path(args.msvc_notices)]
required += [Path(args.crt_dir)/name for name in ['msvcp140.dll','vcruntime140.dll','vcruntime140_1.dll']]
required += [Path(args.dotnet_root)/name for name in ['shared/Microsoft.NETCore.App/10.0.15/coreclr.dll','host/fxr/11.0.0/hostfxr.dll','LICENSE.txt','ThirdPartyNotices.txt']]
required += [Path(args.qt_kit)/'sbom'/(module+'-6.12.1'+suffix) for module in ['qtbase','qtsvg'] for suffix in ['.spdx.json','.cdx.json']]
missing=[str(f) for f in required if not f.is_file()]
if missing:p.error('Missing packaging inputs: '+', '.join(missing))
archives=[]
for module in ['qtbase','qtsvg']:
 matches=list(Path(args.qt_sources).glob(module+'-*.tar.gz'))
 if len(matches)!=1:p.error('Provide exactly one pinned source archive for '+module)
 archives.append((module,matches[0]))
# A normal .NET build can embed its local project path in CodeView metadata.
# Reject it instead of silently publishing it; use --helper-dir for an anonymous build.
markers=[str(root).replace('\\','/').lower().encode(),str(Path.home()).replace('\\','/').lower().encode()]
for binary in [build/'ark-launcher.exe',helper/'ark-kraken-worker.dll']:
 content=binary.read_bytes().replace(b'\x00',b'').replace(b'\\',b'/').lower()
 if any(marker in content for marker in markers) or re.search(rb'[a-z]:/users/[^/]+/',content):
  p.error('Local build path found in '+binary.name+'; rebuild under an anonymous path with unchanged options')
def safe_member_path(name):
 path=PurePosixPath(name.replace('\\','/'))
 if path.is_absolute() or '..' in path.parts or any(':' in part for part in path.parts):
  p.error('Unsafe path in dependency source archive')
 return path.parts
# Validate all member names before producing any output.
for module,archive in archives:
 with tarfile.open(archive) as tar:
  for member in tar:safe_member_path(member.name)
stage.mkdir(parents=True)
def cp(src,dst):dst.parent.mkdir(parents=True,exist_ok=True);shutil.copy2(src,dst)
def tree(src,dst):shutil.copytree(src,dst,dirs_exist_ok=True)
cp(build/'ark-launcher.exe',stage/'ark-launcher.exe')
for f in build.glob('*.dll'):cp(f,stage/f.name)
for name in ['generic','iconengines','imageformats','networkinformation','platforms','styles','tls','licenses']:
 if (build/name).is_dir():tree(build/name,stage/name)
for f in helper.iterdir():
 if f.is_file() and f.suffix!='.pdb':cp(f,stage/'kraken'/f.name)
dotnet=Path(args.dotnet_root)
tree(dotnet/'shared/Microsoft.NETCore.App/10.0.15',stage/'kraken/runtime/shared/Microsoft.NETCore.App/10.0.15')
tree(dotnet/'host/fxr/11.0.0',stage/'kraken/runtime/host/fxr/11.0.0')
for name in ['LICENSE.txt','ThirdPartyNotices.txt']:cp(dotnet/name,stage/'kraken/runtime'/name)
for f in Path(args.crt_dir).glob('*.dll'):cp(f,stage/f.name)
cp(Path(args.msvc_notices),stage/'licenses/msvc/ThirdPartyNotices.txt')
cp(root/'third_party/msvc-redist-list.txt',stage/'licenses/msvc/Redist.txt')
for rel in ['LICENSE','THIRD_PARTY_NOTICES.md']:cp(root/rel,stage/rel)
tree(root/'third_party/prospero-kraken',stage/'licenses/prospero-kraken')
for module,archive in archives:
  with tarfile.open(archive) as tar:
   for m in tar:
    parts=safe_member_path(m.name)
    if not m.isfile():continue
    if len(parts)>=3 and parts[1]=='LICENSES':
     dst=stage/'licenses/qt'/module/Path(*parts[2:]);dst.parent.mkdir(parents=True,exist_ok=True);dst.write_bytes(tar.extractfile(m).read())
    name=parts[-1].lower() if parts else ''
    if name.startswith(('license','copying','copyright','notice')) or name=='qt_attribution.json':
     dst=stage/'licenses/qt/upstream-notices'/module/Path(*parts[1:]);dst.parent.mkdir(parents=True,exist_ok=True);dst.write_bytes(tar.extractfile(m).read())
qt=Path(args.qt_kit)
for module in ['qtbase','qtsvg']:
 for name in [module+'-6.12.1.spdx.json',module+'-6.12.1.cdx.json']:
  # Upstream SBOM build paths are metadata, not copyright/license notices.
  data=json.loads((qt/'sbom'/name).read_text(encoding='utf8'))
  import re
  def scrub(value):
   if isinstance(value,dict):return {k:scrub(v) for k,v in value.items()}
   if isinstance(value,list):return [scrub(v) for v in value]
   if isinstance(value,str) and re.search(r'(?i)[A-Z]:[/\\]Users[/\\]',value):return '<caminho de build upstream omitido>'
   return value
  target=stage/'licenses/qt/sbom'/name;target.parent.mkdir(parents=True,exist_ok=True)
  target.write_text(json.dumps(scrub(data),ensure_ascii=False,indent=2),encoding='utf8')
tree(root/'third_party/dxc-notices',stage/'licenses/dxc')
(stage/'LEIA-ME.txt').write_text('ARK 0.0.1 - Windows x64\n\nExtraia toda a pasta e abra ark-launcher.exe. Mantenha DLLs, plugins e kraken/runtime juntos.\n\nFerramenta experimental: leitura/carregamento e execucao inicial; nao executa jogos completos.\nTeste inicial: 100 instrucoes, 1000 ms. O hash da entrada pode levar mais tempo.\nNenhum jogo comercial, firmware ou chave de console acompanha este pacote.\n\nA biblioteca e os novos relatorios sao gravados na pasta de dados do usuario do Windows. Revise caminhos pessoais antes de compartilhar seus novos relatorios.\n\nOs fontes da aplicacao e das dependencias acompanham esta Release em arquivos ZIP separados. Consulte THIRD_PARTY_NOTICES.md.\n',encoding='utf8')
manifest=[{'file':f.relative_to(stage).as_posix(),'sha256':hashlib.sha256(f.read_bytes()).hexdigest()} for f in sorted(stage.rglob('*')) if f.is_file()]
(stage/'MANIFEST-SHA256.json').write_text(json.dumps(manifest,indent=2),encoding='utf8')
print(json.dumps({'files':len(manifest),'portableBytes':sum(f.stat().st_size for f in stage.rglob('*') if f.is_file())}))
