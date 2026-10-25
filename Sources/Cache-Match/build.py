"""Build the read-only resolver. Set CXX and SDKROOT when using a separate toolchain."""
from pathlib import Path
import os
import subprocess

S=Path(__file__).resolve().parent
cxx=os.environ.get('CXX') or subprocess.check_output(['/usr/bin/xcrun','--find','clang++'],text=True).strip()
sdk=os.environ.get('SDKROOT') or subprocess.check_output(['/usr/bin/xcrun','--show-sdk-path'],text=True).strip()
out=S/'build';out.mkdir(exist_ok=True)
common=[cxx,'-std=c++20','-O2','-Wall','-Wextra','-Werror','-isysroot',sdk,'-I',str(S)]
subprocess.run(common+[str(S/'cache_match.cpp'),'-o',str(out/'cache-match-inspect')],check=True)
subprocess.run(common+['-Wno-unused-function',str(S/'test_resolvers.cpp'),'-o',str(out/'test-resolvers')],check=True)
subprocess.run([str(out/'test-resolvers')],check=True)
print('Built read-only tool: '+str(out/'cache-match-inspect'))
