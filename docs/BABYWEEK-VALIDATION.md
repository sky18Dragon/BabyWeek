# BabyWeek 重构验证记录

日期：2026-12-04。版本：3.0.0 软件候选；分支 `feature/babyweek-only`。上游基线 `4c8f5fa15871c76441eb062a773dd9f236f1a270`，规划提交 `33da24b`；存储提交 `bfd9d26`、功能重构 `b0f3852`、镜像版本同步 `8864cd4`。用户已授权代码重构与本地版本管理。

## 实施范围

保留原孕周主页、宝宝/妈妈页、插画、文案、横竖屏和中英文；新增三键配置、摘要确认、错误恢复和内部双槽 NVS。移除体重、胎动、启动器、跨应用手势、SD 仓储/迁移与专用诊断。板级共享总线、显示/触摸驱动、分区和旧应用 ID 数值保留。每日调度统一为 00:01（保留 15 秒提前唤醒）。

## 软件检查

- 宿主测试：25/25，包括新增无触摸配置与 NVS 故障测试；C++ 使用 `-Wall -Wextra -Werror`。UI token 0 违规。
- 420 张实际 C++ 渲染器预览：横竖屏 × 中英文，包含原详情全周数及新增焦点/保存失败/恢复页面。未翻译 0、缺字 0、小于 16 px 0、文字越界/重叠 0、命中区警告 0。850 条 16–17 px 项目为原英文说明等 caption-tier 统计，保留既有字号体系。
- 与实施前实际渲染基线逐字节比较：孕周主页、宝宝、妈妈相关 **332 个 1-bit 帧缓冲全部一致**。设置交互页面允许本次修改。
- 人工查看新增横竖屏的焦点、设置、摘要和错误图，文字与选中态可见。预览没有运行硬件驱动，不证明物理残影、按钮时序或触摸体验。
- 原版 78/78 与本版 25/25 数量差异来自删除体重、胎动与 SD 专属测试；保留模块检查并新增配置/三键回归，不把原结果计作本版通过。

## 原生构建

PlatformIO 6.1.19 / espressif32 6.11.0 / ESP-IDF 5.4.1；最终源码的三种构建均成功，构建描述均为版本 3.0.0；release 镜像头另经 esptool 读取确认。release 静态 RAM 17,540 / 327,680 字节，应用 Flash 5,015,158 / 8,388,608 字节。这里是链接器占用，不是运行时峰值。

| 配置 | 结果 | firmware.bin 字节 | SHA-256 |
| --- | --- | ---: | --- |
| `sticky-release` | 成功 | 5,015,824 | `923915d3dda6d5dbbc341d2e3c06142b23e504585b00567312149ef5ef0c1e24` |
| `sticky-debug` | 成功 | 5,085,808 | `8b4eec5ac6c9ba470a24b77f12e89d4aad5ae474395e0fbfadf82d30810d4cc4` |
| `sticky-power-test` | 成功 | 5,085,808 | `f3a169dfb2d79b596f686a775f8e8bd9bd99aa1f3875f6899a420d94a3c19f30` |

产物位于 `.pio/build/<配置>/firmware.bin`。这是应用镜像，不是已写入设备的证据。首次烧录需要结合该环境生成的启动器、分区表与实际 flash 参数处理。

文档链接检查通过：83 个 Markdown 文件、162 个本地目标；`git diff --check` 通过。被移除源码的历史链接固定到上游基线提交。


## 本地复现与证据位置

见 [开发流程](DEVELOPMENT.md)。忽略的本地证据：`build/refactor-host-tests.log`、`build/refactor-native-builds.log`、`build/refactor-markdown-links.log`、`build/refactor-preview.log`、`build/refactor-visual-comparison.txt`、`build/ui-before/`、`build/ui-after/`。预览日期都是合成测试数据，无用户孕期资料。

## 尚未验证

未识别/连接/烧录设备，未执行断电、无卡冷启动、RTC 失效恢复、旋转、触摸、休眠唤醒、电流、续航或残影实测。SSD1677/SSD2677 与实际 Flash 容量仍须识别。NVS 假实现只能验证应用处理路径，不能代替 ESP-IDF/Flash 的真实断电行为。

本轮没有推送、PR、合并或发布。真机步骤见 [待填检查表](pregnancy/hardware-regression-checklist.md)。
