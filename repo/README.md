# MHGU 世界风格太刀

**[English guide · Installation, ZR controls & move list](README.en.md)**　·　[中文操作表](#操作)

> **Want to use ZR?** Equip **World Style (世界风格)** at the Item Box first. Reopen the style list, highlight **世界风格**, and press **X** to switch between **GU (R)** and **World (ZR)**. Look for **当前操作：世界** in the left panel. [See the menu](docs/world-controls.png)

**本mod完全免费by_幼刀CDD&GPT**

请从本仓库免费下载，切勿购买。选择「世界风格」时，左上角会显示署名，右上角显示 GitHub 账号 **CDD0321**，说明框底部有 [B 站实机演示](https://www.bilibili.com/video/BV1mTC2zKE12/) 和免费声明。

在《怪物猎人 XX / Generations Ultimate》的 Windows Recomp 版中，为太刀增加独立的「世界风格」。保留 GU 狩技，支持 GU 和《世界》两套按键。

**[下载玩家安装包](https://github.com/CDD0321/MHGU-WORLD-STYLE-LONG-SWORD/releases/download/v1.3/MHGU_WORLD_STYLE_v1.3_Recomp.zip)**　·　[版本与源码](https://github.com/CDD0321/MHGU-WORLD-STYLE-LONG-SWORD/releases)　·　[构建说明](BUILD.txt)

## 安装

本版在 MHGU 1.4.0、Windows MHGURecomp 0.21.0 环境下测试。其他版本、联机及第三方 MOD 组合尚未全面验证。

1. 退出游戏，备份存档，将旧版世界太刀和其他替换太刀动作的 MOD 移出 `mods`。
2. 下载 **Recomp.zip**，将其中的 `MHGU_WORLD_STYLE` 文件夹放进 `mods`。插件路径应为 `mods/MHGU_WORLD_STYLE/romfs/nativeNX/plugins/mhw_ls_rebuild.nro`。
3. 启用 MOD，装备太刀，在道具箱的「更改风格·狩技」里选中并确认装备「世界风格」。
4. 重新打开风格列表，光标停在「世界风格」上，按 **X** 切换。左侧第一行显示「当前操作：世界」时，气刃键是 **ZR**。再按一次 **X** 切回 GU，气刃键恢复为 **R**。

卸载前先将太刀切回原生风格，保存并退出游戏，再移出本 MOD。

## 操作

按键按游戏内标记书写。世界操作下，**R** 负责收刀和奔跑，**ZR** 负责气刃招式。

| 动作 | GU 操作 | 世界操作 |
| --- | --- | --- |
| 持刀气刃斩 | R | ZR |
| 收刀状态拔刀气刃斩 | 奔跑时 R + X + A | ZR |
| 见切斩 | 攻击后 R + A | 攻击后 ZR + A |
| 特殊纳刀 | 攻击后 R + B | 攻击后 ZR + B |
| 小居合 / 大居合 | 特殊纳刀后 X / R | 特殊纳刀后 X / ZR |
| 气刃突刺 | R + X | ZR + X |
| 快速踏步斩 | 翻滚后 X | 翻滚后 X |

白刃以上，气刃突刺命中后会起跳。可以按 X 提前下劈，也可以等待自动下劈。出刀时机会影响七段伤害在各部位的分布。

## 玩法特色

- **动作与衔接**　调整基础攻击、气刃连段、袈裟斩、翻滚派生和收刀跑动，重新校准输入窗口、位移和转向。
- **判定与手感**　调整动作值、卡肉和回气，重做气刃兜割的刀路采样与七段结算。
- **音效与特效**　调整特殊纳刀、居合、气刃突刺和兜割的光效与声音，配合 GU 猎人语音。部分效果按《冰原》实机录像仿制。
- **移动用药**　奔跑时可以使用回复药等道具。回复药逐渐回血，翻滚会打断剩余回复。秘药仍一次结算。

## 开发与致谢

基于坏実（[Akumi-xu](https://github.com/Akumi-xu)）的[世界风格太刀 v1.2](https://github.com/Akumi-xu/MHW-Long-Sword-Moveset-for-MHGU/releases/tag/v1.2) 二次开发。CDD 负责本版设计和实机调整，GPT / Codex 辅助开发。感谢参与测试和反馈的猎人。游戏及原始素材权利归 CAPCOM。

[插件源码](01_plugins/mhw_ls_rebuild/)使用 C 和 Rust。编译时需要同一版本的 Recomp 包恢复动作挂点数据。安装游戏时只需下载 Recomp 包。

