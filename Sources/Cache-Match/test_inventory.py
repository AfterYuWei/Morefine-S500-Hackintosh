from pathlib import Path
import importlib.util
import json
import shutil
import struct
import tempfile

ROOT=Path(__file__).resolve().parent
(ROOT/'build').mkdir(exist_ok=True)
spec=importlib.util.spec_from_file_location('inventory',ROOT/'Tools/cache_inventory.py');module=importlib.util.module_from_spec(spec);spec.loader.exec_module(module)
def u32(b,o,v):struct.pack_into('<I',b,o,v)
def u64(b,o,v):struct.pack_into('<Q',b,o,v)
def fixture(directory,base=0x7ff900000000,suffix='.other3'):
    main=bytearray(0x4000);child=bytearray(0x4000)
    for b,address,uuid in [(main,base,bytes(range(16))),(child,base+0x10000,bytes(range(16,32)))]:
        b[:16]=module.MAGIC;u32(b,16,552);u32(b,20,1);b[88:104]=uuid
        struct.pack_into('<QQQII',b,552,address,0x4000,0,5,5)
    u64(main,224,base);u64(main,232,0x40000);u32(main,392,0x800);u32(main,396,1)
    struct.pack_into('<16sQ32s',main,0x800,child[88:104],0x10000,suffix.encode())
    u32(main,448,0x1000);u32(main,452,1);u64(main,0x1000,base+0x11000);u32(main,0x1018,0x2000)
    name=module.IMAGE.encode()+b'\0';main[0x2000:0x2000+len(name)]=name
    (directory/'dyld_shared_cache_x86_64h').write_bytes(main);(directory/('dyld_shared_cache_x86_64h'+suffix)).write_bytes(child)
    return main,child
cases=[]
with tempfile.TemporaryDirectory(dir=ROOT/'build') as temporary:
    directory=Path(temporary)
    for base in [0x7ff800000000,0x7ff900000000]:
        for suffix in ['.03','.other3']:
            fixture(directory,base,suffix);c=module.CacheInventory(directory)
            assert c.base==base and c.images[module.IMAGE]==base+0x11000
            m,offset=c.locate(base+0x11000,4096);assert offset==0x1000 and m['file'].cache_path.name.endswith(suffix)
            try:c.locate(base+0x3fff,4096);assert False
            except ValueError:pass
            c.close();cases.append('valid_dynamic_base_uuid_suffix_and_gap')
    for kind in range(17):
        main,child=fixture(directory);main_path=directory/'dyld_shared_cache_x86_64h';child_path=directory/'dyld_shared_cache_x86_64h.other3'
        if kind==0:child[88]^=1
        if kind==1:u32(main,396,65)
        if kind==2:u32(main,392,0xfffffff0)
        if kind==3:main[0x818:0x838]=b'../escape\0'+bytes(22)
        if kind==4:u32(main,20,65)
        if kind==5:u64(child,552,0x7ff900000001)
        if kind==6:u64(child,560,0x100000000)
        if kind==7:u64(child,568,0xfffffff000)
        if kind==8:u32(child,580,7) # init protection exceeds max 5
        if kind==9:u64(main,0x810,0x20000)
        if kind==10:u32(main,452,8193)
        if kind==11:u32(main,448,0xfffffff0)
        if kind==12:u32(main,0x1018,0x4000)
        if kind==13:main[0x2000:0x2400]=b'x'*1024
        if kind==14:u64(main,0x1000,0x1234)
        if kind==15:main[:4]=b'nope'
        if kind==16:
            u32(main,452,2);main[0x1020:0x1040]=main[0x1000:0x1020]
        main_path.write_bytes(main);child_path.write_bytes(child)
        try:module.CacheInventory(directory);raise AssertionError('accepted malformed case '+str(kind))
        except (ValueError,OSError):cases.append('reject_'+str(kind))
    fixture(directory);c=module.CacheInventory(directory)
    with (directory/'dyld_shared_cache_x86_64h.other3').open('ab') as f:f.write(b'x')
    try:c.check_unchanged();assert False
    except ValueError:cases.append('reject_mid_read_change')
    c.close()
result=dict(passed=True,cases=len(cases),labels=cases,scope='Synthetic modern cache tables: varied base, UUID and suffix; per-file UUID chain, VM/file ranges, image tables, malformed suffix, metadata and mutation refusal.')
(ROOT/'build/inventory-tests.json').write_text(json.dumps(result,indent=2)+'\n')
print(json.dumps(result))
