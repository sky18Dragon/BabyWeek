# BabyWeek · 孕周墨水屏

[中文操作指南](docs/README_CN.md) · [English](docs/README_EN.md) · [日本語](docs/README_JA.md) · [更新记录](docs/CHANGELOG.md)

BabyWeek 是为 **Seeed Studio reTerminal Sticky** 开发的孕周显示固件。输入预产期或末次月经第一天后，设备会根据本地日期计算孕周，在墨水屏上显示当前周数、40 周方格和每周插画。按侧键可查看宝宝和妈妈本周的内容。

**当前版本 3.1.2** · 无需 SD 卡或账号 · 可离线使用 · 支持中英文、触摸、三键操作和横竖屏自动切换

| 第 10 周 | 第 15 周 | 第 21 周 | 第 27 周 |
| :---: | :---: | :---: | :---: |
| <img src="assets/pregnancy/week-plates/week-10-strawberry.png" width="150" alt="第 10 周的草莓点刻插画"> | <img src="assets/pregnancy/week-plates/week-15-apple.png" width="150" alt="第 15 周的苹果点刻插画"> | <img src="assets/pregnancy/week-plates/week-21-carrot.png" width="150" alt="第 21 周的胡萝卜点刻插画"> | <img src="assets/pregnancy/week-plates/week-27-cabbage.png" width="150" alt="第 27 周的卷心菜点刻插画"> |

首页使用的[黑白点刻插画](assets/pregnancy/week-plates/README.md)覆盖第 6–40 周。插画和每周内容仅供参考，不能用于判断胎儿发育状况。

## 首次使用

已安装固件的设备可直接按以下步骤设置。从源码安装请先看[构建与烧录](#构建与烧录)。

1. **设置时间。** 用侧键调整数字，按顶键切换字段并选择「下一步」。也可以在时间设置页双击顶键，使用 [Wi-Fi 校时](docs/WIFI-TIME-SYNC.md)。
2. **选择日期来源。** 输入预产期，或输入末次月经的第一天，两者只需填写一项。
3. **核对并保存。** 确认日期后选择「保存」。设备会将配置写入内部存储并读回验证，之后重启直接进入孕周首页。

从 [Pregnancy Journal](https://github.com/sky18Dragon/Pregnancy-Journal) 迁移时需要重新输入日期。BabyWeek 保留孕周、宝宝和妈妈三个页面，移除了体重记录、胎动计数和多应用启动器。旧 SD 卡文件不会被导入或修改。

## 日常操作

| 想做什么 | 操作 |
| --- | --- |
| 切换孕周、宝宝、妈妈页 | 按上侧键或下侧键。单击顶键回首页 |
| 修改日期、切换语言或清屏 | 在首页双击顶键，或点右上角菜单 |
| 选择菜单项 | 侧键移动选中位置，顶键确认 |
| 休眠和唤醒 | 在稳定的浏览页同时按住两个侧键约 2 秒，短按顶键唤醒 |

横屏为 800 × 480，竖屏为 480 × 800。休眠时改变摆放方向，唤醒后才会更新画面。墨水屏刷新期间会忽略输入，请等画面稳定后再操作。

## Wi-Fi 自动校时（可选）

1. 在首页打开设置，选择 **Wi-Fi 自动校时 → 手机配网**。
2. 手机连接屏幕显示的 `BABYWEEK-XXXX` 热点，使用屏幕上的临时密码。手机提示没有互联网时保持连接。
3. 在弹出的登录页选择家庭 **2.4 GHz** 加密网络，输入家庭 Wi-Fi 密码并确认时区。未弹窗时用浏览器打开 `http://192.168.4.1`。
4. 点击「连接并校时」。热点随后关闭，以 Sticky 屏幕上的「校时成功」为准。

默认时区为 UTC+08:00。设备按本地时间每天 **00:01** 自动尝试一次，失败时沿用硬件时钟（RTC）。网络恢复后可选「立即校时」。详见[配网、时区与连接故障排查](docs/WIFI-TIME-SYNC.md)。

孕期资料和网络配置分别保存在设备内部。校时不会上传孕期资料。当前固件未启用 NVS 加密，转交设备前请留意[本地数据的保存方式](docs/pregnancy/storage.md)。

## 构建与烧录

目标硬件为 ESP32-S3、32 MB Flash、8 MB PSRAM 的 reTerminal Sticky。使用 PlatformIO、`espressif32@6.11.0`、ESP-IDF 5.4.1 和 C++17。在仓库根目录执行以下命令可编译发布版。

```sh
pio run -e sticky-release
```

应用镜像位于 `.pio/build/sticky-release/firmware.bin`。依赖安装、主机测试和界面预览见[开发指南](docs/DEVELOPMENT.md)。

> [!WARNING]
> 烧录前请核对面板、串口、Flash 容量和现有分区表。项目默认应用地址为 `0x10000`，实测设备的旧版 64 KiB NVS 布局使用 `0x20000`。在这类设备上直接使用默认上传会覆盖存储区。请先阅读[分区识别与升级步骤](docs/DEVELOPMENT.md#sticky-with-64-kib-legacy-nvs)。

## 验证状态

| 范围 | 结果 |
| --- | --- |
| 软件检查 | 3.1.1 通过 27 项主机检查，472 张界面预览无布局警告。3.1.2 发布、调试和功耗测试三个配置均编译通过 |
| [基础功能实测](docs/BABYWEEK-VALIDATION.md#device-trial) | 一台 Sticky 已验证无卡设置、重启恢复、三页切换、旋转、触摸及手动休眠唤醒 |
| [3.1.2 联网实测](docs/WIFI-TIME-SYNC.md#验证记录) | 手机选网提交后，设备成功获取网络时间，写入并读回 RTC |
| [待验证项目](docs/pregnancy/hardware-regression-checklist.md) | 跨夜定时唤醒、长时间断网走时、电池续航和 SSD2677 面板兼容性 |

## 帮助与贡献

遇到问题时，先查[中文操作指南](docs/README_CN.md)或[联网排查指南](docs/WIFI-TIME-SYNC.md#每日行为与排查)。如仍能复现，请在当前仓库的 Issues 中提供固件版本、供电方式、复现步骤和设备提示。请遮盖孕期日期、网络名称、密码和设备标识。

欢迎通过 Pull Request 改进文档、固件和硬件验证。提交前请阅读[贡献指南](docs/CONTRIBUTING.md)和[项目架构](docs/ARCHITECTURE.md)。

## 来源与许可

BabyWeek 基于 [sky18Dragon/Pregnancy-Journal](https://github.com/sky18Dragon/Pregnancy-Journal) 重构，硬件开发参考 [Seeed Studio CodeCraft](https://github.com/Seeed-Solution/codecraft-ai-hardware)。项目沿用 [MIT 许可证](LICENSE)。插画和字体的来源及许可见[点刻插画](assets/pregnancy/week-plates/README.md)、[Bebas Neue](assets/fonts/bebas-neue/README.md) 和 [Noto CJK](third_party/noto-cjk/PROJECT-NOTICE.md)。
