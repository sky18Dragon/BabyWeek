> Historical upstream document. Four-app / SD descriptions and old device evidence do not describe or validate BabyWeek 3.0.0. Current scope: [BabyWeek plan](BABYWEEK-REFACTOR-PLAN.md); current UI contract: [CLAUDE.md](CLAUDE.md).

# V1 四应用候选验证与人工交接

日期：2026-10-10。范围：孕周、体重、胎动、设置。固件内版本仍为 `2.0.0`；
本包是未验收候选，不是正式发布。工作区包含原有未提交实现，本次未创建提交或推送。

## 复审阻断

2026-10-10 新增 [代码复审](V1-CODE-REVIEW.md)：7 项确认问题，其中真实 payload 编码与对象命名组合已复现保存失败。既有 73/73 和构建通过不代表可验收；当前候选不得发布，先修复并补齐集成/状态转换验证。设备另有显示刷新停滞，根因尚待定位。

## 复审修复候选（接续）

R01–R07 代码修改已完成；76/76 C++ 测试、8 个 Python 用例及三个固件配置构建通过。
真实 domain→repository 集成另验证旧 CRC 文件名兼容、冲突处理和恢复读取。
本轮包为 `dist/v1-reviewfix-20261010/`，历史 candidate 包保持原状态。
release SHA-256：`f086d3523d001619f8af0f6352a1cb6f98b6ddd926bac0e1cc1ee3428c04ab2c`。
release RAM 107,116 B，Flash 4,481,076 B。release 已烧录并通过写入哈希校验（57.482 秒），实机复测进行中；显示停滞根因未关闭。

## 胎动栈修复接续

实机发现 kicks 任务栈溢出后，已将重试编码缓冲移出调用栈并调整任务栈。
新包 `dist/v1-kickfix-20261010/`，release SHA-256：
`7bc9b30ba742f28f5e45880347aef7cfaf89f4fc4d38e20e070c24f14f3daba1`。
76 项 C++、8 项 Python 与三配置构建通过，烧录校验通过。用户确认胎动计数保留、
保存成功且统计可见，串口 tx=6 成功；任务栈余量 4,096 B。用户确认再次启动后三项数据保留；对应日志为 deep_sleep/ext1，故记为深睡唤醒恢复通过，随后串口硬件复位（power_on）已恢复到 tx=12 / live=5，真实供电切断和写入中断电场景仍待验证。
原 reviewfix 包保留为失败证据，不能继续作为通过版本。

## 自动验证

- 主机测试：最终结果见下方运行证据；覆盖四应用 ID/命中图、无业务闹铃睡眠策略、
  胎动编码/异步失败/42 槽只读扫描与独立清除、计数时间边界、366 条分页加载、
  1,024 槽快照/恢复/分页/tombstone 满额、换卡与迟到结果拒绝。
- Markdown：`python3 tools/check_markdown_links.py`；diff：`git diff --check`。
- 固件：无空格镜像 `/private/tmp/reterminal_sticky_build`，构建
  `sticky-release`、`sticky-debug`、`sticky-power-test`。最终构建证据与校验值随包保存。
- 横/竖屏中文启动器和体重 Dashboard/History 由主机 Canvas 生成并逐张检查。
  字体新增字符经 `generate_chinese_font_assets.py --extend-existing` 补齐，保留旧字形位图。
- 编译后反汇编检查：恢复索引 apply 直接帧 1,440 B、恢复加载 368 B、快照 decode
  包装 32 B、存储启动 48 B（最终 release ELF 已复核）。这些不是完整调用链/运行栈余量。

## 当前候选包

当前包为 `dist/v1-hotplugfix-20261010/`：三个配置的固件、ELF、引导/分区文件、
主机和构建/烧录日志、源码摘要、插拔失败前日志、启动日志及 STATUS.json。
release SHA-256：`eab17adcc80cc4d813d737341b9fa96ab4abb7b15e52e4af64874a7298528371`。
修复设置页未跟随异步卡状态刷新、旧触摸可能按新状态解释的问题；当前原卡热插拔复测通过，页面自动恢复且三项数据保留；跨卡测试仍待完成。
当前 release RAM 109,220 B、Flash 4,481,432 B；debug/power-test/release 构建分别为
27.707 / 25.185 / 26.488 秒，烧录 81.608 秒且哈希校验通过。
76 项 C++ 和 8 项 Python 用例通过；启动恢复 tx=13 / live=5 / objects=5 / ready=1，
两次全屏刷新 ESP_OK。旧包保留各轮证据，均不得作为正式发布包。

## 当前必须人工完成的节点

首轮检查未发现 USB Sticky 串口。随后用户连接了设备，并确认卡可直接用于测试、
没有需保留的记录；release 已烧录并通过写入校验。首轮随后发现 storage worker 栈溢出，原候选已单独保留为 before-stackfix，
不得发布。修复栈预算和自动事务恢复校验的新候选已通过 73 项主机回归及三配置构建，
两项修复版本进入 Settings、删除与初始化已通过现场操作；随后发现初始化未更新恢复视图（V1-REG-03），第三项修复已通过主机 73/73 与三配置构建，已重新烧录正常启动，初始化操作复测进行中。本轮逐项证据见
[V1 实机验收记录](V1-HARDWARE-RESULTS.md)。触摸、断电、换卡与功耗仍须实际执行；
历史单卡 debug 结果不计作本次验收通过。

1. 用数据 USB 线连接 Sticky；准备至少三张目标范围 FAT32 卡与包含原 NVS 胎动
   数据的设备。先备份现有 `PREGJNL`，不要自动合并不同数据集。
2. 按 [开发流程](DEVELOPMENT.md) 的无空格镜像烧录 release。确认实际串口后执行
   `pio run -e sticky-release -t upload --upload-port <实际串口>`，并保留 115200 串口日志。
3. 执行 [需求 V1-A01–V1-A15](PROJECT-SPEC.md) 与
   [硬件清单](pregnancy/hardware-regression-checklist.md)。记录固件 SHA、卡型/容量、
   挂载代次、日志、屏幕照片、每项 PASS/FAIL、栈/堆余量及日常离线功耗。
4. 特别覆盖真实只读/满卡、慢卡、低电、真实断电/迁移重试、中英文四向触摸和连续
   计数后的残影。软件故障注入不能代替这些证据。
5. 实机通过后才能关闭 V1-11/12、确定正式发布版本并发布；失败则按证据修复与重测。

## 容量与迁移说明

- 体重 366 条、胎动 42 会话；同日期体重更新保留 ID，满额不会自动覆盖。
- 索引最多 1,024 个 key，含 tombstone；不回收删除标记、日志或旧对象。
  首版全量 366 + 42 + 档案/偏好 4 + 旧提醒/产检 20 = 432，剩余 592 槽可留存
  删除标记或其他旧数据。槽位满时拒绝新增，不以“删除释放槽位”误导用户。
- 大恢复工作区一次分配在 PSRAM，约 205 KiB，以日志 `psram_bytes` 为准；
  实机运行栈/堆与长日志时延尚未验收。日志段为 256 KiB × 最多 99,999 段，
  介质容量与实际操作时延会先约束使用，不能宣传无限记录。
- 设置 → MicroSD → 原设备记录，分别选择通用来源与胎动。校验、稳定 ID 导入、
  逐条回读成功后才开放独立清除确认；冲突/损坏/换卡均需重新处理。
  通用清除保留 Reminder/Checkup/Kicks NVS；胎动清除仅针对 `kicks`。
- Kicks 没有单会话历史编辑/删除入口；到 42 会话后需规划备份的数据集。
  体重历史编辑保留原日期。新记录不回写 NVS，没有缺卡 Flash 降级。

## 三项修复候选运行证据（历史，已被替代）

以下为历史 `6b0a…` 候选，不能用作当前设备版本证据：

| 检查 | 结果 |
| --- | --- |
| `./tools/run_host_tests.sh` | PASS 73/73（另含 Python 备份校验 8 项） |
| `python3 tools/check_markdown_links.py` | PASS，60 文件 / 177 本地目标（含本轮实机记录） |
| `git diff --check` | PASS |
| `sticky-debug` | SUCCESS，23.472 s |
| `sticky-power-test` | SUCCESS，28.194 s |
| `sticky-release` | SUCCESS，22.120 s |
| release 静态 RAM / Flash | 106,980 B（32.6%）/ 4,463,756 B（53.2%） |
| release `firmware.bin` SHA-256 | `6b0a879158b26df4c5d98662385858bb1fa07e3afd4d0b7c13d2011a94a29eb7` |
| 386 份工作区输入摘要清单 SHA-256 | `2923084c3f1deedee70eeeb9551600dbf1947e24ff4743dec0062833065ca3db` |

上表记录三项修复候选的实际 release 二进制；烧录日志另记录写入和校验结果。

原始日志、各配置 ELF/生成 sdkconfig、二进制及包内校验在候选目录保存。
输入清单覆盖 src/components/boards、主机测试源码、构建配置与工具，已逐文件核对构建镜像；
依赖/工具链版本见 BUILD.log。静态 RAM 不是动态堆/PSRAM 或运行栈实测。
上述结果不替代人工验收，V1-11 和正式发布关闭条件仍未满足。

## 用户调整的验收范围

2026-10-10：用户决定放弃英文测试，英文四向标为 SKIPPED；不得将双语四向整体描述为通过。其余 V1 验收继续执行。

## SPI 阻塞修复候选接续

体重确认保存遇到屏幕 SPI 完成等待阻塞，当前包改为 `dist/v1-spifix-20261010/`，release SHA-256 `56a9b49be81fa6a135f8cac139b938e49fc7bd8541420d051301badc66909444`。76 项 C++、8 项 Python、三个配置构建及烧录校验通过；启动恢复 tx=36、live=5。确认保存与连续刷新待实机复测；前述 hotplugfix 包为历史证据。

## 统一人工验收方式（2026-10-10）

按用户要求，后续改用[统一人工测试清单](V1-MANUAL-TEST-CHECKLIST.md)批量执行并汇总问题，停止逐项聊天提问。上一条同日替换询问纳入 W02，尚未收到结果，不记通过。人工完成可执行项目后统一排查失败项；需要专业环境的项目记阻塞，英文测试按用户决定跳过。
