# 验证与性能记录

本次测量日期为 2026 年 12 月 14 日。环境为 Windows x64 build 26300、Intel Core Ultra 7 155H、Intel Arc Graphics、OpenGL 4.6 驱动 32.0.101.8331、Visual Studio 2026 Community、MSBuild 18.10.1、MSVC 14.51.36231。性能数据均取 Release x64，设备负载、驱动与电源设置会影响结果。

## 复现实测

从仓库根目录打开 PowerShell 7，按需运行。

```powershell
.\scripts\build.ps1 -Configuration Debug -Rebuild -Test -Software
.\scripts\build.ps1 -Configuration Release -Rebuild -Test -Software
.\scripts\build.ps1 -Configuration Release -LongIdle
.\scripts\build.ps1 -Configuration Release -Benchmark
```

- `-Test` 先执行控制台回归、跨进程协作和两条绘制路径的点选测试，再启动 `--smoke`，最后用 `--verify` 检查实际 MFC 视图、对话框和业务路径。
- `-Software` 用 `--verify-software` 绕过 WGL 初始化，在 CPU 路径重跑桌面回归。默认路径若显卡不可用也会自动回退，可从检查日志首行确认。
- `-LongIdle` 单独留出 95 秒，验证同机客户端长时间编辑后仍能读取自己的账号。普通回归另行检查关闭共享后旧连接失效。
- `-Benchmark` 生成 1,501 条记录并进行数据基准，再执行完整窗口帧基准和真实计时器测试。机器负载较重时可单独运行此项。

测试使用独立临时库。结果位于 `out/checks/<配置>/`。窗口结果在 `BJUT-Trace-Review` 和 `BJUT-Trace-CPU` 中，包含 `checks.txt`、`business.txt` 和 PNG 截图。正常完成时末行显示 `ALL MFC WORKFLOWS PASSED`。界面测试直接创建 MFC 控件，使用窗口消息、按钮命中与键鼠处理函数，原生文件选择器由预置测试路径替代。截图只采集测试程序自身。

## 三轮图形测试

每轮每个尺寸执行 12 帧预热，再记录 150 帧，三轮共 2,700 个样本。表中的 FPS 和 P95 分别取三轮对应指标的中位数。每轮 FPS 等于 1000 除以平均帧时间（毫秒）。P95 为按帧时间升序排列后的 95% 分位值，越低越好。

| 窗口尺寸与缩放 | 场景 | 优化前 FPS | 优化后 FPS | 优化后 P95 毫秒 |
| --- | --- | ---: | ---: | ---: |
| 1600 × 965，100% | 旋转 | 33.23 | 99.20 | 11.37 |
| 1600 × 965，100% | 路线时间轴 | 50.06 | 280.18 | 5.31 |
| 1920 × 1080，125% | 旋转 | 25.19 | 74.60 | 14.94 |
| 1920 × 1080，125% | 路线时间轴 | 39.54 | 211.10 | 6.62 |
| 3072 × 1824，200% | 旋转 | 10.36 | 65.26 | 16.91 |
| 3072 × 1824，200% | 路线时间轴 | 16.02 | 94.71 | 12.79 |

测量的是**离屏整帧吞吐量**。旋转模拟右键拖动，每帧更新相机和三维场景。路线测试逐帧推进模拟时间轴，复用静态三维底图。两者均包含文字、控件和地图合成、同尺寸内存 DC 的 BitBlt 及 GdiFlush，不包含显示器同步、桌面合成与录屏。3K 旋转时三维视口按半宽半高绘制，停止后恢复；上表无法用于推算全分辨率静态画质下的连续旋转性能。

[初始基线](baseline.csv) · [三轮汇总](performance/frames.csv) · [逐帧分段记录](performance/samples.csv) · [测量代码](../src/desktop/app/Benchmark.cpp)

## 回放与空闲

另在 1920 × 1080 窗口中用真实的 15 毫秒 Windows 定时器和消息泵驱动 9 秒回放，仍输出到内存 DC。三轮各呈现 576 帧，帧率中位数 **64.03 FPS**。除开始前的预绘外，三维场景与静态侧栏重画次数均为 0。回放由经过时间推进，短时卡顿不会让路线越播越慢。

每轮再观察两段各约 3.16 秒的空闲期。六段均无新帧、无三维重绘、无侧栏重绘，仍处理了数据版本检查。两段的进程 CPU 时间中位数分别为 15.62 和 31.25 毫秒。该数值为 Windows 进程累计 CPU 时间差，受系统计时精度影响。

[真实计时器和空闲记录](performance/timers.csv) · [消息泵与断言](../src/desktop/verification/Timing.cpp)

## 1,501 条线索

在临时数据库中经正式命令写入 1,500 条招领和 1 条带路线的寻物。写入、登录和建库时间不计入查询时间。这里没有图片批量加载和网络延时。下表取三轮中位数。

| 操作 | 单轮次数 | 平均毫秒 | P95 毫秒 |
| --- | ---: | ---: | ---: |
| 完整快照 | 25 | 5.0260 | 6.2794 |
| 数据未变化时检查版本 | 200 | 0.0053 | 0.0060 |
| 关键词与同义词筛选 | 50 | 0.5737 | 1.0146 |
| 按路线筛选 | 50 | 0.0225 | 0.0269 |
| 匹配排序与取前 12 条 | 50 | 0.9673 | 1.8739 |
| 分类、地点与状态统计 | 50 | 0.0726 | 0.1082 |

[各轮数据](performance/data.csv) · [数据构造与结果校验](../tests/core/Measure.cpp)

## 功能回归

| 范围 | 已覆盖的行为 |
| --- | --- |
| 账号与存储 | 首次注册、重名、错误口令、修改密码、切换身份、重新打开磁盘库、正式和体验数据隔离 |
| 图文发布 | 同名物品、错误日期与闰日、无效照片、编辑后保留或移除照片、撤下、重新发布、过期版本冲突 |
| 匹配与交接 | 跨午夜、同义词、名称和颜色冲突、分层地点、路线加分、六项合计、馆内定位后继续申请、切换到其他物品时清除预选关联、申请权限、重复提交、多人并发核验、撤回、留言、双确认 |
| 管理 | 逐条已读、批量已读、举报处理、下架恢复、停用恢复、非参与者无法读取对话、导出排除私密内容 |
| 地图 | 77 个地点、26 个分区、路网连通性、屋盖点选、地图与楼层切换、同名记录、高 DPI 和奇数尺寸、移动方向、滚轮停止后恢复画质 |
| 协作 | 两个客户端和额外子进程通过真实 TLS 回环连接，验证邀请、图片跨包传输、冲突、状态刷新、长时间编辑、断线后回本机和重新加入 |

Debug 和 Release 均已全量重建并通过默认路径与强制 CPU 路径回归。运行包在含空格和中文的独立目录中解压，EXE 通过冷启动与完整界面回归，内附源码用 PowerShell 7 调用 VS 2026 重新生成并通过 Release 测试。局域网测试使用本机 `127.0.0.1` 跨进程，尚未在两台实体电脑之间验证校园网络、防火墙或网卡环境。软件渲染验证功能一致性，性能表仅代表本机 OpenGL。

## 模型复验

编译和运行无需安装建模工具。若要检查资源，Python 3 可运行第一条，第二条使用 Blender 5.2。请按安装位置将 `blender` 换为可执行文件路径。

```powershell
python -B tests/assets/check_map.py --assets
blender -b --factory-startup --python-exit-code 1 -P tests/assets/check_blender.py
```

11 项 Python 资源测试及 3 个 BLEND、3 个 GLB 的逐一重开或重新导入均已通过。检查内容包括连续平屋盖的上下角点、退进的幕墙、地点和分区编号、默认相机与外链依赖。

要改地图，编辑 `tools/modeling/campus.py` 和 `floors.py` 后运行 `python -B tools/modeling/export_data.py` 重建 `data.inc`。建筑和场地几何在同目录的 `site_model.py`、`buildings.py`、`yifu.py`、`indoor.py` 等文件中。以下命令会覆盖相应的模型产物。

```powershell
blender -b --factory-startup --python-exit-code 1 -P tools/modeling/build.py -- --no-render
blender -b --factory-startup --python-exit-code 1 -P tools/modeling/landmark.py -- --no-render
```

第一条更新校园与馆内网格、BLEND 和 GLB，第二条更新单体建筑源模型。修改网格后请重新生成解决方案，以更新嵌入资源。[原始资料及地图边界](sources.md)。
