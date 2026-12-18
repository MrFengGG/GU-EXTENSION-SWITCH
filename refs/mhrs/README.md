> 世界风格太刀已经转交给我的朋友制作，地址：[https://github.com/CDD0321/MHGU-WORLD-STYLE-LONG-SWORD](https://github.com/CDD0321/MHGU-WORLD-STYLE-LONG-SWORD)
>
> My friend [CDD0321](https://github.com/CDD0321/MHGU-WORLD-STYLE-LONG-SWORD) has taken over development of the World-Style Long Sword.

# 崛起风格太刀 / Rise-Style Long Sword v1.32.0-Recomp

**安卓用户请注意**　除 [morerokk/MHGURecomp](https://github.com/morerokk/MHGURecomp) 外，其他安卓版本请下载**完整版**。两版功能相同，只装一份。

**Android users**　If you use any build other than [morerokk/MHGURecomp](https://github.com/morerokk/MHGURecomp), download **Full**. Both editions have the same features. Install only one.

| 下载 / Download | 如何选择 / Which to use |
| --- | --- |
| [完整版 / Full · 32 MiB](https://github.com/Akumi-xu/MHRS-Style-Long-Sword-for-MHGU-Recomp/releases/download/v1.32.0-Recomp/MHRS-Style-Long-Sword-v1.32.0-Recomp-Full.zip) | 已合并 23 个 ARC，不依赖运行时合并。 / Includes 23 pre-merged archives. No runtime merging required. |
| [ARC 裁剪版 / ARC Trimmed · 11.3 MiB](https://github.com/Akumi-xu/MHRS-Style-Long-Sword-for-MHGU-Recomp/releases/download/v1.32.0-Recomp/MHRS-Style-Long-Sword-v1.32.0-Recomp-ARC-Trimmed.zip) | 适用于支持 ARC 差分合并的 Recomp。 / For Recomp builds that support ARC merging. |

[发布页 / Release](https://github.com/Akumi-xu/MHRS-Style-Long-Sword-for-MHGU-Recomp/releases/tag/v1.32.0-Recomp)

### 1.32 更新

- 翔虫落地后，猎人会按当前左摇杆方向继续移动。松开摇杆即可进入急停，消除重复起跑造成的延迟。
- 针对快速变向后持续奔跑、按键无响应的问题，增加松杆后自动退出异常奔跑的保护。

### What's new in 1.32

- After a Wiredash, movement follows the current stick direction. Releasing the stick now starts braking immediately without a second run startup delay.
- Added a fallback to exit a stuck run after the stick returns to neutral if rapid direction changes leave other controls unresponsive.

### 安装和设置 / Installation and settings

MHGU 1.4.0 · Recomp + Forge

退出游戏，备份存档并移出旧版及其他太刀招式 MOD。Windows 将 ZIP 内的 `romfs` 解压至 `mods/MHGU_Rise_Longsword/`。安卓使用 Recomp 的 ZIP 导入功能。装备太刀，在装备箱的「更改风格・狩技」中选择「崛起风格」。A 设置替换技，X 打开共用设置，L/R 翻页。卸载前换回原生风格，退出游戏后移除本 MOD。

Close the game, back up your save and remove older versions and conflicting Long Sword movesets. On Windows extract `romfs` to `mods/MHGU_Rise_Longsword/`. On Android use Recomp's ZIP import. Equip a Long Sword and select Rise Style under Change Style/Hunter Arts at the Item Box. Press A for Switch Skills, X for shared settings and L/R to change pages. To uninstall, select a vanilla style, exit and remove the mod.

此前在 Windows Recomp 0.22.2 单人任务中测试了落地急停、转向、奔跑、翻滚和拔刀。安卓端持续奔跑问题仍待实机确认。正式安装包和联机未另测。

Previous single-player testing on Windows Recomp 0.22.2 covered braking, turning, running, rolling and drawing after landing. The stuck-run fix still needs confirmation on Android. The final packages and multiplayer were not separately tested.

[源码与构建 / Source and build](rise-v1/BUILD.md) · [GameBanana](https://gamebanana.com/mods/753541) · [早期演示 / Earlier gameplay](https://www.bilibili.com/video/BV11zCBzGEN6/)
