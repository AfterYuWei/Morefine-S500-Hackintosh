# GLDualQuadFix 0.3.4

原生签名页面桥接与运行时缓存布局适配，包含原生同步、ComputeScratch、SubmitGuard、既有 GL 与 21 项视频载荷。源文件、原始整页模板、规范化映像元数据和真实回调测试均在本目录。范围与使用状态见 [图形说明](../../docs/graphics.md)。

先将 `../NootedRed-Current-Source.zip` 解压到 `Sources/`，共享其中固定的 `NootedRed-Current/source/Lilu` 与 `MacKernelSDK`。设置 `CLANG`、`SDKROOT` 后构建：

```sh
CLANG=/path/to/clang SDKROOT=/path/to/MacOSX.sdk python3 build_kext.py
```

输出在 `build/package/Kexts/GLDualQuadFix.kext`；依赖位置可由 `GRAPHICS_DEPS` 指定，不安装 EFI。运行 `python3 test_callbacks.py` 可在隔离适配器中编译实际回调函数体，执行常规和 UBSan 对照；测试输出留在 `Package/`。用户态 `runtime_inspect.cpp` 使用 C++20 与 macOS SDK 编译，检查本进程页面，不提交 GPU。

`runtime_cache_data.hpp` 保存映像身份、元数据掩码和节约束；`runtime_cache.hpp` 为有界状态机；`global_page_data.hpp` / `vcn_page_data.hpp` 保存对应完整页面与载荷。修改生成数据必须重新审查当前缓存与对应函数/引用，不能只放宽 UUID 或短签名。`Payloads/submit_guard.s` 是守卫的汇编来源；原 GL 汇编及 CPU 对照一并保留。

本机离线实际回调有 133,213 项对照和各 512 次并发回调，常规/UBSan 通过；公开源码重建整个签名组件与已部署版本逐字节一致。实际异版本缓存和长期稳定性仍待验证。机器绑定的 EFI 安装/回退脚本及私人部署记录不在公共源码中。许可证见 [LICENSES](../../LICENSES)。
