"""Read-only post-boot gate: expected kexts, real pages, and kernel-written runtime counters."""
from pathlib import Path
from datetime import datetime
import json,plistlib,subprocess
P=Path(__file__).resolve().parent;meta=json.loads((P/'build-info.json').read_text())
R=P/'Reports'/datetime.now().strftime('%Y%m%d-%H%M%S');R.mkdir(parents=True)
def run(name,args,binary=False):
    p=subprocess.run(args,capture_output=True,timeout=45)
    (R/(name+('.plist' if binary else '.txt'))).write_bytes(p.stdout+p.stderr)
    return p.returncode,p.stdout if binary else (p.stdout+p.stderr).decode(errors='replace')
code,loaded=run('loaded-kexts',['/usr/bin/kmutil','showloaded','--list-only']);acode,args=run('boot-args',['/usr/sbin/sysctl','kern.bootargs']);run('boot-time',['/usr/sbin/sysctl','kern.boottime'])
active=code==0 and acode==0 and all(meta[x]['uuid'] in loaded.upper() for x in ['core','gl']) and '-XianVCNEncodeTrial' in args and '-NRedDisplayFix' not in args
result=dict(status='NOT_BOOTED_INTO_RUNTIME_CACHE_CANDIDATE',expected_identities_loaded=active,gpu_submissions=False,checks={})
if active:
    for name,exe in [('GL','gl-inspect'),('Cache','runtime-cache-inspect')]:
        code,text=run(name,[str(P/exe)]);result['checks'][name]=dict(returncode=code,text=text);active&=code==0
    code,data=run('runtime-properties',['/usr/sbin/ioreg','-a','-r','-c','IOPCIDevice'],True)
    nodes=[]
    def visit(value):
        if isinstance(value,dict):
            if 'XianRuntimeCacheAdapterRevision' in value:
                properties={k:v for k,v in value.items() if k.startswith('XianRuntimeCache')}
                if properties not in nodes:nodes.append(properties)
            for v in value.values():visit(v)
        elif isinstance(value,list):
            for v in value:visit(v)
    if code==0:
        try:visit(plistlib.loads(data))
        except Exception as error:result['property_parse_error']=str(error)
    good=len(nodes)==1 and nodes[0].get('XianRuntimeCacheAdapterReady') is True and nodes[0].get('XianRuntimeCacheAdapterRevision')==1 and nodes[0].get('XianRuntimeCacheImageProofs',0)&3==3 and nodes[0].get('XianRuntimeCacheMetalApplied',0)&0x3e==0x3e and nodes[0].get('XianRuntimeCacheVideoApplied',0)&0x3ff==0x3ff
    result['kernel_runtime_properties']=nodes;result['runtime_adapter_executed_and_wrote_all_payload_pages']=good;active&=good
    result['status']='RUNTIME_CACHE_ADAPTER_AND_PAGES_CONFIRMED_APP_REGRESSION_PENDING' if active else 'RUNTIME_CHECK_FAILED_STOP_APP_TESTS'
result['passed']=active;(R/'result.json').write_text(json.dumps(result,ensure_ascii=False,indent=2)+'\n')
print(result['status']);print('报告：'+str(R));print('未提交 GPU 或编码任务。通过后仍需确认 QQ/Codex、网易云原歌单和 Edge 原视频的实际使用。')
raise SystemExit(0 if active else 1)
