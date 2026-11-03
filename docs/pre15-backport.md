# pre15 本地合入版

2026-11-03 将 NootedRed 升为本地 0.9.1、GLDualQuadFix 升为 0.3.5。两组件已部署至本机 SSD EFI；当前状态为 **待重启验证**。这不是官方 0.9.1 发布，也不是整包迁移 pre15。

上游固定为 [steve12311/NootedRed pre15 / 690e6c5](https://github.com/steve12311/NootedRed/tree/690e6c528e59adfa0f0daf12628bf2f1bb4cf8bb)。

| 合入项 | 本地行为 |
| --- | --- |
| 必需 GPU 引擎分配 | PM4 或 SDMA0 分配失败即停止初始化；SDMA0 失败时释放尚未入槽的 PM4 |
| 跨驱动调用位移 | 写入前检查 rel32 的正负范围与地址溢出 |
| OpenGL DualQuad | 只在双源混合时为本机核显设置 DISABLE_DUAL_QUAD；提交目标与原生引用核对 |
| OpenGL SE/CU | 对完整匹配的 0xe000 页应用 256 字节修正块；仅本机 15e7 |
| HEVC Main10 | 增加 Profile 2 能力声明，并替换完整 138 字节参数函数以修正 P010/位深与实际纹理 pitch；仍为试验路径 |

沿用全局原生签名页面验证，保留原生同步、ComputeScratch、SubmitGuard、21 项视频站点选择及运行时布局适配。Darwin 25.6、单核显 1002:15e7、完整页、Mach-O 身份与节 ABI 的限制不放宽；未引入 pre15 的私有 COW/共享区域事务、VPF/FVRC、多系统及多设备范围，也未改变 SIP 或启动参数。继续使用 `-XianVCNEncodeTrial`，不叠加 `-NRedDisplayFix/-NRedVideoFix`。

离线验证包括：构建、构造函数顺序、静态分析、签名、两个源码包独立重建后的签名组件逐字节一致；常规/UBSan 各 141,429 项实际回调与 512 次并发回调、786,432 项 DualQuad 原生指令对照、36 项 Main10 参数对照和 26 项实际核心函数故障/边界对照；另有 68,672 项 SE/CU 原生指令对照，以及 174 项只读解析器对照。当前真实缓存的 16 页重建与候选模板一致。整套 EFI 108 文件已备份，隔离安装/回退及 7 步写入失败演练、ocvalidate 1.0.8 通过。

重启后运行 [检查当前EFI.command](../Tools/GLDualQuadFix/检查当前EFI.command)，确认两个新 UUID、GL 条件 DualQuad/SE、Metal/视频页、SubmitGuard 和运行时位图。检查器不提交 GPU 或编码任务。随后分别确认 QQ/Codex、网易云原歌单和 Edge 原视频；Main10 硬件选择、真实 10 位码流与像素回读需另行验收。

旧版 0.3.4 的正常应用反馈与短时 H.264/HEVC 结果保留在状态摘要的历史字段中，不作为本版实测。UU HEVC 额外排队、DRM、睡眠唤醒、其他系统与长期稳定性没有因本次离线检查而得到验证。
