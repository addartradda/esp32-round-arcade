# Round Screen Arcade — four mini games for ESP32-S3 360×360

面向 **ESP32-S3 + 360×360 圆形屏幕** 的四合一游戏固件/源码。一个固件内含四款游戏，开机进入游戏选择菜单：

| 游戏 | 类型 | 源码 |
|---|---|---|
| **BAS — Birds and Saws** | 跳跃躲避 | `firmware/ESP32Game/games/BasGame.h` |
| **PINBALL — Pinballvania** | 体感弹球 | `firmware/ESP32Game/games/PinballGame.h` |
| **PIXEL FLIGHT** | 3D 飞行射击 | `firmware/ESP32Game/games/PixelFlightGame.h` |
| **PICOBLOX** | 滚块解谜 | `firmware/ESP32Game/games/PicobloxGame.h` |

固件只包含 **最小硬件运行时（显示/触摸/IMU/电源/音频）+ 游戏选择菜单 + 四个游戏**，不包含导航、BLE 等其它功能。

![游戏选择菜单](screenshots/MENU.png)
![电源关闭确认框](screenshots/POWER_CONFIRM.png)

![BAS](screenshots/BAS_2_action.png)
![Pinballvania](screenshots/PINBALL_2_level1.png)
![Pixel Flight](screenshots/PIXELFLIGHT_1_chase.png)
![Picoblox](screenshots/PICOBLOX_1_stage1.png)

## 硬件要求

- ESP32-S3，32 MB Flash + 8 MB Octal PSRAM
- 360×360 圆形 IPS 屏（ST77916，QSPI）
- 电容触摸（CST816，I2C）
- 六轴 IMU（QMI8658，I2C）
- I2S 直推 Class-D 功放 / 喇叭
- 电源键 + 电池自锁电路

引脚定义见 `firmware/ESP32Game/include/pin_config.h`。使用了该硬件布局的板子可直接刷写预编译固件。

## 刷写预编译固件

预编译镜像为 `dist/ROUNDARCADE_app.bin`，旁边有 `ROUNDARCADE_manifest.json`，包含字节数、SHA-1 / SHA-256 和校验信息。

```text
esptool.exe --chip esp32s3 -p COMx -b 460800 write_flash 0x10000 dist/ROUNDARCADE_app.bin
```

- **只写 `0x10000`（app 分区）**，不要刷 `0x0`，不要改 bootloader / 分区表；
- 刷完自动重启，**进入游戏选择菜单**；
- 点击菜单卡片进入对应游戏；
- 在任意游戏中 **双击实体电源键** 返回游戏选择菜单，可重新选择游戏；
- 在 **任意界面（游戏菜单或任意游戏）长按实体电源键 3 秒**，圆屏弹出电源关闭确认框：
  - 点击 `CANCEL` 取消并继续当前界面；
  - 点击 `POWER OFF` 确认关机（关闭屏幕背光并进入面板睡眠，释放电池自锁，若 USB 供电则回落到深睡）；
- 恢复其它固件请刷回原来的 app 镜像（同样只写 `0x10000`）。

## 游戏操作

### BAS — Birds and Saws

- 触屏左半屏 = 向左跳，右半屏 = 向右跳；标题画面点任意一侧开始；
- 躲开锯片和陷阱，越往上分数越高；撞到后显示 GAME OVER，再点屏幕重开；
- 128×128 原生像素按 3× 输出到 360×360 圆屏，带 PICO-8 风格音效和音乐；
- 双击实体电源键返回游戏菜单。

### PINBALL — Pinballvania

- 体感操控：向左倾斜/逆时针转动 = 左挡板，向右倾斜/顺时针转动 = 右挡板；
- 进入游戏画面后会自动标零一次（仅本次会话，不写入 NVS；平放时会等待拿起竖直后完成）；
- 标题画面左上 `CAL` 手动重新标零并保存（覆盖本次自动标零）、右上 `SENS` 切换灵敏度；
- 短按屏幕 = 继续 / 发射；长按屏幕 = 加速下落；
- 顶部显示时间 / 关卡 / 收集进度，Boss 关底部显示半长直线血条（`boss` 标识 + 按血量比例填充）；
- 游戏进度（关卡 / NG+ / 用时）保存在本机 NVS，刷写 app 分区不丢失；进入游戏时自动标零一次（仅本次会话），手动 `CAL` 覆盖并保存；
- 双击实体电源键返回游戏菜单。

### PIXEL FLIGHT

- 进入后竖直持稳约 0.5 秒自动标零；左右倾转 = 转向；前倾 = 俯冲，后倾 = 拉升；
- 触屏左半屏按住 = 机炮连射；左半屏双击 = 发射追踪导弹（绿锁约 0.5 秒，满锁后可发射）；
- 右半屏单击（快速松手）= 滚转闪避（短暂无敌，有冷却）；右半屏长按 = 加速飞行；右半屏自下往上滑动 = 向上 360° 翻转机动；
- 6 格血量；无尽巡逻敌机；连续击杀累积连击倍率；每 10 击杀升 1 关（加血、加导弹）；王牌敌机、修复/补弹补给、敌机导弹告警与闪避判定；
- 实体电源键单击切换视角 `CHASE → COCKPIT → TOP`，双击返回游戏菜单；最高分写入本机 NVS。

### PICOBLOX — 滚块解谜

- 触屏 **45° 斜滑**：左上 = 左，右上 = 上，右下 = 右，左下 = 下；正上 / 正下 / 正左 / 正右滑动也会自动吸附到直觉方向，轻滑即可触发；
- **双击屏幕** = 在 1× 与 0.5× 缩放之间切换（对应 PICO-8 O 键）；
- **单击屏幕**（松手后约 0.55 秒确认，避开双击窗口）= 分身后切换当前活动方块（对应 PICO-8 X 键）；分身后屏幕两侧会短暂显示活动方块标记，底部显示提示；
- 翻转滚块到达出口，**只有整块直立停在出口格上才能过关**；共 33 关，包含脆弱砖块、软/重机关、可开合桥梁、分身与合体机关；掉出平台或踩碎脆弱砖块会掉落并重新开始本关；
- 原版物理动画：红色方块带原版地面投影阴影；滚出平台边缘按原版分阶段表现（边缘翻滚 → 悬空倾倒 → 加速翻滚下落），下落过程由前方平台瓦片遮挡；落入终点空槽时方块在平台面裁切并沉入；
- 当前关卡进度自动保存在本机 NVS，下次进入继续；通过全部 33 关后显示通关画面，点屏从第 1 关重新开始；
- 128×128 内部渲染按原版 PICO-8 等距投影和调色板 3× 输出，带原版 5512.5 Hz 采样音效（移动、机关、桥梁、分身、合体、过关、失败）；
- 双击实体电源键返回游戏菜单。

### 电源确认（所有界面通用）

- 长按实体电源键达到 3 秒即弹出确认框，游戏/菜单在弹窗期间暂停并忽略游戏触摸；
- 弹窗出现时若手指正按在屏幕上，必须先松手再重新点击按钮；
- `POWER OFF` 按钮仅在按钮内按下并在按钮内松开时生效。

## 从源码编译

需要：

- Arduino CLI 或 Arduino IDE
- ESP32 Arduino core 3.3.10（3.x）
- `GFX Library for Arduino`（1.7.0 或更新，`moononournation/Arduino_GFX`）
- `SensorLib`（0.5.0 或更新，`lewisxhe/SensorLib`，包含 QMI8658 与 CST816 驱动）

文件结构：

```text
firmware/
  ESP32Game/
    ESP32Game.ino          # 最小硬件运行时 + 游戏选择菜单 + 四个游戏入口
    include/
      GameMenu.h          # 开机游戏选择菜单（四张卡片）
      PowerConfirm.h      # 长按电源键确认关机和显示层叠加
      RoundUi.h           # 共用字体/颜色/圆角矩形 UI 工具
      BoardRoundPanel.h   # 圆屏面板、背光、电池自锁与电源键
      RoundPanelInit.h    # ST77916 初始化表
      pin_config.h        # 引脚定义
      PortScale.h         # 466 逻辑画布 ↔ 360 物理屏幕映射
    games/                # 四个游戏实现
    resources/            # 精灵、字体、关卡与音频采样资源
  build_game_branch.py    # 一键编译合并固件并生成 dist/ + manifest
```

使用脚本编译：

```text
python firmware/build_game_branch.py --cli arduino-cli --libraries /path/to/arduino/libraries
```

或直接用 Arduino CLI 编译 `firmware/ESP32Game`：

```text
arduino-cli compile --fqbn esp32:esp32:esp32s3:FlashSize=32M,PartitionScheme=app13M_data7M_32MB,PSRAM=opi,CDCOnBoot=cdc --libraries /path/to/arduino/libraries firmware/ESP32Game
```

输出位于 `.build/out-roundarcade/ESP32Game.ino.bin`，脚本同时写出 `dist/ROUNDARCADE_app.bin` 和 `dist/ROUNDARCADE_manifest.json`。

## 截图

`screenshots/` 目录下为 360×360 界面与游戏画面截图/渲染预览：

- 菜单与电源确认：`MENU.png`、`POWER_CONFIRM.png`
- BAS：`BAS_1_title.png`、`BAS_2_action.png`、`BAS_3_gameover.png`
- PINBALL：`PINBALL_1_title.png`、`PINBALL_2_level1.png`、`PINBALL_3_boss_lvl5.png`
- PIXEL FLIGHT：`PIXELFLIGHT_1_chase.png`、`PIXELFLIGHT_2_green_lock.png`、`PIXELFLIGHT_3_cockpit.png`
- PICOBLOX：`PICOBLOX_1_stage1.png`、`PICOBLOX_2_split.png`、`PICOBLOX_3_zoomout.png`

## 授权与致谢

本项目包含对既有 PICO-8 游戏/创意的非商业移植与致敬，**仅供学习与个人非商业使用**；原作版权与授权归原作者所有。完整来源与授权说明见 [CREDITS.md](CREDITS.md) 和 [LICENSE.md](LICENSE.md)。
