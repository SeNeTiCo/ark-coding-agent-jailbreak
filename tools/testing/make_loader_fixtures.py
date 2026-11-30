"""Original inert ELF64 fixtures. No Sony code, keys, SDK or game data."""
import json
import struct
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2] / "tests/fixtures/loader"
ROOT.mkdir(parents=True, exist_ok=True)

def elf(code, flags=7):
    data = bytearray(0x100 + len(code))
    data[:16] = b'\x7fELF\x02\x01\x01' + bytes(9)
    struct.pack_into('<HHIQQQIHHHHHH', data, 16, 2, 62, 1, 0x400100, 64, 0, 0, 64, 56, 1, 0, 0, 0)
    struct.pack_into('<IIQQQQQQ', data, 64, 1, flags, 0, 0x400000, 0, len(data), 0x200, 0x1000)
    data[0x100:] = code
    return data

def put(name, data):
    (ROOT / name).write_bytes(data)

code = b'\xb8\x2a\x00\x00\x00\x48\xa3' + struct.pack('<Q', 0x400180) + b'\xf4'
valid = elf(code)
put('known.elf', valid)
large=bytearray(valid)
struct.pack_into('<Q',large,64+40,34*1024*1024)
put('large-bss.elf',large)
folder = ROOT / 'folder'
(folder / 'sce_sys').mkdir(parents=True, exist_ok=True)
(folder / 'eboot.bin').write_bytes(valid)
(folder / 'sce_sys/param.json').write_text(json.dumps({'titleId':'PPSA00000','titleName':'Original ELF experiment'}), encoding='utf-8')
put('invalid.pkg', b'NOT A PKG')
pkg = bytearray(4096)
pkg[:4] = bytes.fromhex('7f434e54')
struct.pack_into('>I', pkg, 0x18, 4096)
put('header-only.pkg', pkg)

def package(payload, flags=0):
    names = b'entry_names\x00eboot.bin\x00'
    table_start = 4096
    names_start = table_start + 64
    elf_start = names_start + len(names)
    result = bytearray(elf_start + len(payload))
    result[:4] = bytes.fromhex('7f434e54')
    struct.pack_into('>I', result, 0x10, 2)
    struct.pack_into('>I', result, 0x18, table_start)
    struct.pack_into('>IIIIIIQ', result, table_start, 0x200, 0, 0, 0, names_start, len(names), 0)
    struct.pack_into('>IIIIIIQ', result, table_start+32, 0x500, 12, flags, 0, elf_start, len(payload), 0)
    result[names_start:elf_start] = names
    result[elf_start:] = payload
    return result

put('accessible.pkg', package(valid))
put('flagged.pkg', package(valid, flags=1))
corrupt_package = package(valid)
struct.pack_into('>I', corrupt_package, 4096+32+16, 0xffffffff)
put('corrupt-table.pkg', corrupt_package)
bad_name = package(valid)
struct.pack_into('>I', bad_name, 4096+32+4, 0xffffffff)
put('bad-name.pkg', bad_name)
put('accessible-no-extension.data', package(valid))

def self_image(payload, properties=0x804):
    result = bytearray(4096 + len(payload))
    struct.pack_into('<IBBBBIHHQHHI', result, 0, 0xeef51454, 0, 1, 1, 0x12, 1, 512, 0, len(result), 1, 0, 0)
    struct.pack_into('<QQQQ', result, 32, properties, 4096, len(payload), len(payload))
    result[64:64+120] = payload[:120]
    result[4096:] = payload
    return result

put('plain-ps5.self', self_image(valid))
put('protected-ps5.self', self_image(valid, 0x806))
put('compressed-ps5.self', self_image(valid, 0x80c))
put('self-in-pkg.pkg', package(self_image(valid)))

def raw_pfs(payload, encrypted=False, signed_bits=0):
    block = 65536
    result = bytearray(5*block)
    struct.pack_into('<QQ',result,0,2,20130315)
    mode=8 | (4 if encrypted else 0) | (1 if signed_bits else 0) | (2 if signed_bits==64 else 0)
    struct.pack_into('<H',result,0x1c,mode)
    struct.pack_into('<I',result,0x20,block)
    struct.pack_into('<QQQQ',result,0x28,1,4,5,1)
    def dirent(inode, kind, name):
        raw = name.encode()
        size=(16+len(raw)+1+7)&~7
        return struct.pack('<IIII',inode,kind,len(raw),size)+raw+bytes(size-16-len(raw))
    superroot = dirent(1,2,'flat_path_table')+dirent(2,3,'uroot')
    root = dirent(3,2,'eboot.bin')
    for index, mode, data, loc in [(0,0x4000,superroot,2),(1,0x8000,b'',0),(2,0x4000,root,3),(3,0x8000,payload,4)]:
        inode_size=0x310 if signed_bits==64 else 0x2c8 if signed_bits else 0xa8
        start=block+index*inode_size
        struct.pack_into('<HHIQQ',result,start,mode,1,0,len(data),len(data))
        struct.pack_into('<I',result,start+0x60,1 if data else 0)
        if signed_bits:
            pointer=start+(0x68 if signed_bits==64 else 0x64)+32
            struct.pack_into('<Q' if signed_bits==64 else '<I',result,pointer,loc)
        else:
            struct.pack_into('<I',result,start+0x64,loc)
        if data: result[loc*block:loc*block+len(data)]=data
    return result

pfs = raw_pfs(valid)
put('plain.pfs', pfs)
put('signed32-layout.pfs',raw_pfs(valid,signed_bits=32))
put('signed64-layout.pfs',raw_pfs(valid,signed_bits=64))
put('protected.pfs', raw_pfs(valid, True))
bad_pfs=bytearray(pfs)
struct.pack_into('<I',bad_pfs,65536+3*0xa8+0x64,99999)
put('bad-block.pfs',bad_pfs)
fih = bytearray(4096+len(pfs))
fih[:4]=bytes.fromhex('7f464948')
struct.pack_into('<H',fih,6,1)
struct.pack_into('<QQQ',fih,0x10,4096,len(pfs),0)
fih[4096:]=pfs
put('plain-ps5.pkg',fih)
fih_protected=bytearray(fih)
fih_protected[5]=0x80
put('protected-ps5.pkg',fih_protected)
put('arithmetic.elf', elf(bytes.fromhex('48c7c0010000004883c002f4')))
put('syscall.elf',elf(bytes.fromhex('b8140000000f05f4')))
put('loop.elf',elf(bytes.fromhex('ebfe')))
put('io.elf',elf(bytes.fromhex('e480f4')))
sce_elf=bytearray(valid)
struct.pack_into('<H',sce_elf,16,0xfe10)
put('sce-type.elf',sce_elf)
dynamic = elf(code)
dynamic.extend(bytes(0x1e0 - len(dynamic)))
struct.pack_into('<H', dynamic, 56, 2)
struct.pack_into('<Q', dynamic, 64+32, len(dynamic))
struct.pack_into('<IIQQQQQQ', dynamic, 120, 2, 4, 0x140, 0x400140, 0, 64, 64, 8)
for index, (tag, value) in enumerate([(1, 0), (5, 0x4001c0), (10, 16), (0, 0)]):
    struct.pack_into('<QQ', dynamic, 0x140+index*16, tag, value)
dynamic[0x1c0:0x1d0] = b'liboriginal.so\x00\x00'
put('dependencies.elf', dynamic)
metadata_only=bytearray(dynamic)
metadata_only.extend(bytes(0x320-len(metadata_only)))
struct.pack_into('<H',metadata_only,56,3)
struct.pack_into('<IIQQQQQQ',metadata_only,176,1,0,0x300,0x500000,0,32,32,0x100)
struct.pack_into('<Q',metadata_only,0x158,0x500000)
metadata_only[0x300:0x310]=b'liboriginal.so\x00\x00'
put('metadata-no-guest-permission.elf',metadata_only)
metadata_read=bytearray(metadata_only)
metadata_read[0x100:0x10b]=b'\x48\xa1'+struct.pack('<Q',0x500000)+b'\xf4'
put('metadata-guest-read-denied.elf',metadata_read)
bad_dynamic = bytearray(dynamic)
struct.pack_into('<Q', bad_dynamic, 0x148, 0xffff)
put('bad-dependencies.elf', bad_dynamic)
put('truncated.elf', valid[:60])
wrong_arch = bytearray(valid)
struct.pack_into('<H', wrong_arch, 18, 183)
put('wrong-arch.elf', wrong_arch)
bad_size = bytearray(valid)
struct.pack_into('<Q', bad_size, 64 + 32, 0x300)
put('bad-segment.elf', bad_size)
put('invalid-memory.elf', elf(b'\x48\xa3' + struct.pack('<Q', 0xdeadbeef)))
put('readonly.elf', elf(code, flags=5))
put('nop.elf', elf(b'\x90\xf4'))
put('mov64.elf', elf(b'\x48\xb8' + struct.pack('<Q', 0x1122334455667788) + b'\xf4'))
put('truncated-opcode.elf', elf(b'\xb8', flags=5)[:0x101])
# Restrict memsz to the last byte so reading the immediate fails (no BSS bytes).
truncated = bytearray((ROOT / 'truncated-opcode.elf').read_bytes())
struct.pack_into('<Q', truncated, 64 + 40, len(truncated))
put('truncated-opcode.elf', truncated)
print(ROOT)
