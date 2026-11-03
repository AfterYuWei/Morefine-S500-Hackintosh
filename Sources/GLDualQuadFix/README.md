# GLDualQuadFix 0.3.5

Backports pre15 conditional DualQuad, OpenGL SE/CU, and experimental HEVC Main10 parameters onto the existing global validated-page architecture. Native synchronization, ComputeScratch, SubmitGuard, the 21-site video selection, Darwin 25.6 and single 1002:15e7 gates remain. No private COW, shared-region hook, FVRC, SIP or boot-argument change is included.

Pair with the local NootedRed 0.9.1 backport and -XianVCNEncodeTrial. Main10 is experimental; CPU tests do not establish hardware pixel correctness or stability. See docs/pre15-backport.md for the current acceptance state. Prior 0.3.4 application feedback does not validate this revision.

Extract the adjacent NootedRed-Current-Source.zip, set CLANG and SDKROOT, and run python3 build_kext.py. GRAPHICS_DEPS can point to the extracted source/ dependencies. SOURCE_DATE_EPOCH is fixed to 1793664000. This build uses the existing pinned compiler and MacOSX15.5.sdk; record their exact versions for byte-identical builds. No EFI installation occurs.

python3 test_callbacks.py compiles the actual callback bodies for normal and UBSan checks, including every-byte OpenGL page rejection, native validation outputs, layout relocation and concurrency. test_gl_blend.c exhaustively executes native/patched instructions for PCI, blend and buffer cases. gl_inspect.c and runtime_inspect.cpp inspect this process only and submit no GPU work.

The new SE/CU block occupies 256 bytes in GL page 0xe000; Main10 replaces one complete 138-byte encoder function. Provenance is in pre15-integration.json and assembly references in Payloads/. Full native page matching, image identity and section ABI restrictions are retained. Upstream licenses and attribution remain.
