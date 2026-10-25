"""Bounded, read-only modern x86_64h cache inventory. No .map or fixed UUID/base."""
from pathlib import Path
import os
import re
import struct

MAGIC=b'dyld_v1 x86_64h\0'
IMAGE='/System/Library/Extensions/AMDRadeonX5000MTLDriver.bundle/Contents/MacOS/AMDRadeonX5000MTLDriver'
DEFAULT=Path('/System/Volumes/Preboot/Cryptexes/OS/System/Library/dyld')
class CacheInventory:
    def __init__(self,directory=DEFAULT):
        self.directory=Path(directory).resolve(strict=True);self.files=[];self.mappings=[]
        try:
            main,header=self.open_file('dyld_shared_cache_x86_64h')
            self.uuid=header[88:104].hex();self.base,self.size=struct.unpack_from('<QQ',header,224)
            if not self.base or self.base>=1<<47 or not self.size or self.size>(1<<36) or self.base+self.size>1<<47:raise ValueError('shared region bounds')
            offset,count=struct.unpack_from('<II',header,392)
            if not 0<count<=64:raise ValueError('modern subcache table required')
            entries=self.read_file(main,offset,count*56)
            seen=set()
            for i in range(count):
                uuid,relative,raw_suffix=struct.unpack_from('<16sQ32s',entries,i*56)
                if b'\0' not in raw_suffix:raise ValueError('unterminated suffix')
                suffix=raw_suffix.split(b'\0',1)[0].decode('ascii')
                if not re.fullmatch(r'\.[A-Za-z0-9_.]{1,30}',suffix) or '..' in suffix or suffix in seen:raise ValueError('unsafe or duplicate subcache suffix')
                seen.add(suffix);child,h=self.open_file('dyld_shared_cache_x86_64h'+suffix)
                if h[88:104]!=uuid:raise ValueError('subcache UUID disagrees with main table')
                ranges=[m for m in self.mappings if m['file'] is child]
                if relative>=self.size or min(m['address'] for m in ranges)!=self.base+relative:raise ValueError('subcache VM offset disagrees with mappings')
            self.mappings.sort(key=lambda m:m['address'])
            for i,m in enumerate(self.mappings):
                if m['address']<self.base or m['size']>self.base+self.size-m['address']:raise ValueError('mapping outside shared region')
                if i and self.mappings[i-1]['address']+self.mappings[i-1]['size']>m['address']:raise ValueError('overlapping VM mappings')
            image_offset,image_count=struct.unpack_from('<II',header,448)
            if not 0<image_count<=8192:raise ValueError('modern image table bounds')
            metadata=next(m for m in self.mappings if m['file'] is main and m['file_offset']==0)
            limit=min(metadata['size'],16*1024*1024)
            if image_offset<456 or image_offset+image_count*32>limit:raise ValueError('image table outside read-only metadata')
            self.images={}
            for i in range(image_count):
                entry=self.read_file(main,image_offset+i*32,32);address=struct.unpack_from('<Q',entry)[0];path_offset=struct.unpack_from('<I',entry,24)[0]
                if path_offset<456 or path_offset>=limit:raise ValueError('image path outside metadata')
                raw=self.read_file(main,path_offset,min(1024,limit-path_offset))
                if b'\0' not in raw:raise ValueError('unterminated image path')
                path=raw.split(b'\0',1)[0].decode('utf-8')
                if path in self.images or not path.startswith('/'):raise ValueError('duplicate or malformed image path')
                if not any(m['address']<=address<m['address']+m['size'] for m in self.mappings):raise ValueError('unmapped image')
                self.images[path]=address
            if IMAGE not in self.images:raise ValueError('target image missing')
            self.check_unchanged()
        except Exception:
            self.close();raise
    def open_file(self,name):
        path=self.directory/name
        fd=os.open(path,os.O_RDONLY|getattr(os,'O_NOFOLLOW',0));handle=os.fdopen(fd,'rb');self.files.append(handle)
        handle.cache_path=path
        handle.initial_stat=os.fstat(handle.fileno())
        h=self.read_file(handle,0,552)
        if h[:16]!=MAGIC:raise ValueError('cache architecture/header mismatch')
        offset,count=struct.unpack_from('<II',h,16)
        if not 552<=offset<=65536 or not 0<count<=64:raise ValueError('mapping table bounds')
        data=self.read_file(handle,offset,count*32)
        for i in range(count):
            address,size,file_offset,max_prot,init_prot=struct.unpack_from('<QQQII',data,i*32)
            if address%4096 or size%4096 or file_offset%4096 or not size or address>=1<<47 or size>(1<<47)-address or file_offset>handle.initial_stat.st_size or size>handle.initial_stat.st_size-file_offset:raise ValueError('mapping/file bounds')
            if init_prot&~max_prot or not init_prot&1 or max_prot&~7:raise ValueError('mapping protection')
            self.mappings.append(dict(address=address,size=size,file_offset=file_offset,max_protection=max_prot,initial_protection=init_prot,file=handle))
        return handle,h
    @staticmethod
    def read_file(handle,offset,size):
        if offset<0 or size<0 or offset>handle.initial_stat.st_size or size>handle.initial_stat.st_size-offset:raise ValueError('read exceeds file')
        data=os.pread(handle.fileno(),size,offset)
        if len(data)!=size:raise ValueError('short read')
        return data
    def locate(self,address,size):
        found=[m for m in self.mappings if m['address']<=address and size<=m['address']+m['size']-address]
        if len(found)!=1:raise ValueError('range is not in one unique cache mapping')
        m=found[0];return m,m['file_offset']+address-m['address']
    def check_unchanged(self):
        for handle in self.files:
            before=handle.initial_stat;after=os.fstat(handle.fileno())
            if (before.st_dev,before.st_ino,before.st_size,before.st_mtime_ns)!=(after.st_dev,after.st_ino,after.st_size,after.st_mtime_ns):raise ValueError('cache file changed during inventory')
    def close(self):
        for handle in self.files:handle.close()
