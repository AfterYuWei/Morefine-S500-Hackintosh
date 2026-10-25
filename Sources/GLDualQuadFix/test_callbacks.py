from pathlib import Path
import subprocess,json
W=Path(__file__).resolve().parent;S=W;P=W/'Package';(P/'Validation').mkdir(parents=True,exist_ok=True)
adapter=(W/'Tests/adapter.cpp.in').read_text()
actual=(S/'GLDualQuadFix.cpp').read_text().split('namespace {',1)[1].split('void start()',1)[0]
tests=(W/'Tests/cases.cpp.in').read_text()
source=W/'callback_test.cpp';source.write_text(adapter+actual+tests)
results=[]
for mode,flags in [('normal',[]),('ubsan',['-fsanitize=undefined','-fno-sanitize-recover=all'])]:
    exe=W/('callbacks-'+mode);r=subprocess.run(['/usr/bin/clang++','-std=c++23','-O2','-Wall','-Wextra','-Werror','-Wno-unused-variable',*flags,'-I'+str(S),str(source),'-o',str(exe)],capture_output=True,text=True);assert r.returncode==0,r.stderr
    r=subprocess.run([str(exe)],capture_output=True,text=True,timeout=90);assert r.returncode==0,r.stdout+r.stderr
    record=dict(mode=mode,**json.loads(r.stdout));results.append(record);print(json.dumps(record),flush=True)
(P/'Validation/runtime-callback-tests.json').write_text(json.dumps(results,indent=2)+'\n')
