"""Generate review-only full-page profiles. Never installs, writes EFI, or submits GPU."""
from pathlib import Path
from datetime import datetime
import hashlib
import json
import subprocess
import fcntl
from cache_inventory import CacheInventory,IMAGE

P=Path(__file__).resolve().parent
report=P/'Reports'/datetime.now().strftime('%Y%m%d-%H%M%S-%f');report.mkdir(parents=True)
inventory=None
previous=json.loads((P/'previous-page-hashes.json').read_text())['pages']
try:
    run=subprocess.run([str(P/'cache-match-inspect')],capture_output=True,text=True,timeout=30)
    (report/'resolver.ndjson').write_text(run.stdout);(report/'resolver.stderr').write_text(run.stderr)
    if run.returncode:raise ValueError('complete-function resolver rejected; see resolver.stderr')
    records=[json.loads(line) for line in run.stdout.splitlines()]
    summary=records[0]
    if summary.get('type')!='summary' or not summary.get('passed') or summary['surface_patch_count']!=4 or summary['video_patch_count']!=21:raise ValueError('incomplete plan')
    inventory=CacheInventory()
    if inventory.uuid!=summary['cache_uuid'] or inventory.base!=summary['unslid_base']:raise ValueError('live cache and file inventory disagree')
    if inventory.images[IMAGE]-inventory.base!=summary['metal_image_rva']:raise ValueError('image table disagrees with complete-function resolver')
    pages=[];seen=set();buffers=[]
    for r in records[1:]:
        rva=r['shared_offset'];original=bytes.fromhex(r['original']);patched=bytes.fromhex(r['patched'])
        if r.get('type')!='page' or len(original)!=4096 or len(patched)!=4096 or rva%4096 or rva in seen:raise ValueError('page shape/uniqueness rejected')
        seen.add(rva);mapping,offset=inventory.locate(inventory.base+rva,4096)
        disk=inventory.read_file(mapping['file'],offset,4096)
        previous_match=False
        if disk not in (original,patched):
            known=previous.get(hex(rva))
            previous_match=bool(known and hashlib.sha256(original).hexdigest()==known['original'] and hashlib.sha256(patched).hexdigest()==known['current'] and hashlib.sha256(disk).hexdigest()==known['previous'])
            if not previous_match:raise ValueError('file page differs from complete original, current or exact known previous states')
        if original!=patched and mapping['initial_protection']!=5:raise ValueError('code patch outside RX mapping')
        actual=fcntl.fcntl(mapping['file'].fileno(),50,b'\0'*1024).split(b'\0',1)[0].decode()
        paths=sorted({str(mapping['file'].cache_path),str(mapping['file'].cache_path.resolve()),actual})
        pages.append(dict(shared_offset=hex(rva),file_offset=hex(offset),paths=paths,original_sha256=hashlib.sha256(original).hexdigest(),patched_sha256=hashlib.sha256(patched).hexdigest(),changed_bytes=sum(a!=b for a,b in zip(original,patched)),disk_state='NATIVE' if disk==original else 'EXACT_PREVIOUS_PATCHED' if previous_match else 'EXACT_KNOWN_PATCHED',initial_protection=mapping['initial_protection']))
        buffers.append((rva,original,patched))
    if len(pages)!=summary['page_count'] or not 1<=len(pages)<=128:raise ValueError('page count budget')
    inventory.check_unchanged()
    # Emit only after every function, mapping and preimage has passed.
    candidate=report/'ReviewOnly-Pages';candidate.mkdir()
    for rva,original,patched in buffers:
        (candidate/f'{rva:x}-original.bin').write_bytes(original);(candidate/f'{rva:x}-patched.bin').write_bytes(patched)
    result=dict(status='READ_ONLY_DYNAMIC_MATCH_AND_PAGE_REBUILD_PASSED',checked_at=datetime.now().astimezone().isoformat(),resolver=summary,cache_files=len(inventory.files),cache_mappings=len(inventory.mappings),image_table_entries=len(inventory.images),pages=pages,efi_modified=False,cache_modified=False,gpu_submissions=False,kext_generated=False,automatic_unknown_cache_compatibility_claim=False,requires_review_and_signed_page_build_for_a_different_cache=True)
    (report/'generated-profile.json').write_text(json.dumps(result,ensure_ascii=False,indent=2)+'\n')
    print(result['status']);print(f'完整函数及引用通过，生成 {len(pages)} 页审查副本。当前 0.3.5 模板逐字节相同：{summary["identical_to_current_templates"]}')
    print('未改 EFI 或系统缓存，未生成或安装新 kext。报告：'+str(report))
except Exception as error:
    (report/'rejected.json').write_text(json.dumps(dict(status='REJECTED_NO_INSTALL',reason=str(error),efi_modified=False,cache_modified=False,gpu_submissions=False),ensure_ascii=False,indent=2)+'\n')
    print('REJECTED_NO_INSTALL: '+str(error));print('报告：'+str(report));raise SystemExit(1)
finally:
    if inventory:inventory.close()
