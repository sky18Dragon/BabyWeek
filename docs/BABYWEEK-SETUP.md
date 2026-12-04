# BabyWeek 开发环境与基线

记录日期：2026-12-03（实施前基线，非当前状态；当前结果见 [验证记录](BABYWEEK-VALIDATION.md)）。本轮完成资源下载、环境准备与规划，不包含固件业务修改或设备写入。

## 源码与参考资源

| 内容 | 路径或版本 |
| --- | --- |
| 应用工作区 | `$HOME/Documents/BabyWeek` |
| 上游 | `https://github.com/sky18Dragon/Pregnancy-Journal` |
| 应用基线 | `4c8f5fa15871c76441eb062a773dd9f236f1a270` |
| 规划分支 | `docs/babyweek-refactor-plan` |
| Seeed 参考仓库 | `build/reference/codecraft-ai-hardware`，已被现有 `build/` 忽略规则排除 |
| Seeed 来源 | `https://github.com/Seeed-Solution/codecraft-ai-hardware` |
| Seeed 版本 | `2eebaf6e4f0af1652502c7a09ab8b093ae1be54b` |

已阅读 Seeed 根 README、AGENTS、应用工作流、Sticky Device 与 Target 资料，以及原项目 README、代理规则、开发流程和相关源代码。

## 技能检查

以下 8 个完整技能目录已存在于 `$HOME/.agents/skills`，逐文件比对与此次 Seeed 下载版本相同，无需重复覆盖安装：

- `codecraft-development-ideate`
- `codecraft-development-discover`
- `codecraft-development-setup`
- `codecraft-development-develop`
- `codecraft-development-build`
- `codecraft-development-debug`
- `codecraft-development-device-test`
- `codecraft-development-validate`

其中 develop、setup、build、debug、device-test 满足上游要求的五个必备技能。项目不需要云服务技能或 SenseCraft 登录。

## 工具与依赖

| 工具 | 实际状态 |
| --- | --- |
| CodeCraft CLI | 已有 `0.5.1`，执行 discover 与 Sticky ideate context 成功 |
| PlatformIO Core | 已有 `6.1.19`，实际路径 `$HOME/.platformio/penv/bin/pio` |
| Platform | 项目解析为 `espressif32@6.11.0` |
| ESP-IDF | 项目解析为 `framework-espidf@3.50401.0`，对应 5.4.1 |
| Xtensa 编译工具包 | `toolchain-xtensa-esp-elf@14.2.0+20241119` |
| Python 资源环境 | `build/python`，基于本机 Python 3.12 新建 |
| Pillow | 已按 `requirements-dev.txt` 安装 `11.3.0` |
| IDF 托管组件 | `src/idf_component.yml` 声明 `espressif/button: 4.1.6`；原生首次配置解析留到实施阶段 |

`pio pkg install -e sticky-release` 成功，返回依赖已满足；`pio pkg list -e sticky-release` 与 `pio system info` 均成功。没有改动全局 SDK 选择或项目版本声明。

Seeed 注册 Target 使用 ESP-IDF 6.0.2，当前未激活且未安装该精确版本，`codecraft doctor` 返回 `not_run`。本次采用原工程 ESP-IDF 5.4.1，因此不构建该 Seeed 示例，也不宣称通过它的 doctor 或兼容性检查。

## 本地命令

在项目根目录运行，资源与宿主检查使用隔离的 Python 环境：

```sh
source build/python/bin/activate
export PATH="$HOME/.platformio/penv/bin:$PATH"
pio pkg list -e sticky-release
bash tools/run_host_tests.sh
python3 tools/check_markdown_links.py
```

实施后的固件验证命令：

```sh
pio run -e sticky-release
pio run -e sticky-debug
pio run -e sticky-power-test
```

当前工作区路径不含空格，无需原文档所述的临时镜像。PlatformIO 需要写入用户目录下的状态与缓存；受限沙箱中的权限报错不能解释为已安装工具损坏。

## 验证记录

- 原始 Markdown 基线：通过，70 个文件、232 个本地目标。
- 宿主测试：通过，`PASS 78/78`；其中 Python 备份校验测试 8 项通过，UI token 检查 0 违规。
- 新增规划文档后的 Markdown 检查：通过，73 个文件、237 个本地目标。
- Git 差异空白检查：通过；本轮仅增加三份代理规则、需求计划和环境记录文件。
- 固件编译：本轮未执行，固件源与构建输入未修改。
- UI、休眠、面板、RTC、电池与 Flash 实测：未执行。
- 烧录、推送、PR、合并：未执行。

基线日志保存在 `build/baseline-host-tests.log` 与 `build/baseline-markdown-links.log`，不提交机器日志。语义检索工具缺少 Windsurf 凭据，本轮改用 `rg` 和直接源文件阅读。

下一阶段遵循 [重构计划](BABYWEEK-REFACTOR-PLAN.md)。
