# Android · 从普通版自建全特效 / Build full effects from the standard ZIP

## 中文

在电脑上准备 V1.0 通用普通版 ZIP、配对的全特效构建组件、[本地生成的场景](full-effects.md#生成两平台共用场景)及上游的 [Android Recomp 0.21.7 APK](https://github.com/morerokk/MHGURecomp/releases/tag/0.21.7)。普通版保留原动作与音效，构建组件补上全特效 NRO 和原生特效 ARC。另需本机的 MHGU 1.4.0 数据。这里用上游 APK 提供同版本的 ARM64 游戏库。

1. 从本仓库根目录运行下面两条命令。第二条需要干净的上游 0.21.7 checkout。它准备 Android 资源清单、启用两个场景开关、选择独立应用 ID `io.github.morerokk.mhgurecomp.iai.local`，并从你已有的上游 APK 复制配对的 `libmhgugame.so` 到本地构建树。

   ```powershell
   python rise-v1/host/prepare_full_effects.py D:/download/MHRS-Style-Long-Sword-v1.0.0-Recomp-Universal-Standard.zip D:/download/MHRS-Style-Long-Sword-v1.0.0-Recomp-FullEffects-BuildInputs.zip D:/build/generated-scene D:/build/prepared-android
   python rise-v1/host/stage_android.py D:/build/recomp-0217 D:/build/prepared-android D:/download/Android-MHGURecomp.0.21.7.apk
   ```

   脚本将场景与 MOD 放到 `android/iai-assets/iai_scene/` 和 `android/iai-assets/mods/iai_f40/romfs/`。APK 打包后，它们在启动时被释放到应用所选的文件目录，宿主从相对路径读取场景。

2. 参考上游准备 Android SDK（API 35 和 Build Tools）、NDK r27c、SDK 的 CMake 和 Ninja、JDK 17 或更新版。用 MSYS2 UCRT64 shell 进入 Recomp checkout。设置 `ANDROID_HOME` 和 `JAVA_HOME`，将示例里的 NDK 和 CMake 路径改成实际路径。这里使用第一步提供的上游游戏库，因此传入空的 `GEN_SRC`。输出是 `build-android/mhgurecomp.apk`。[Recomp 0.21.7 Android 构建](https://github.com/morerokk/MHGURecomp/blob/0.21.7/docs/research/android.md)

   ```sh
   cd /d/build/recomp-0217
   make -j8 PLATFORM=android ABI=arm64-v8a GEN_SRC= NDK=/d/Android/Sdk/ndk/27.2.12479018 CMAKE_DIR=/d/Android/Sdk/cmake/3.31.6 build-android/mhgurecomp.apk
   ```

3. 安装自建 APK。首次启动选择独立文件目录，再提供自己的 MHGU 1.4.0 游戏数据和副本存档。测试时只加载全特效太刀。日志应显示 `mods/iai_f40/` 下的太刀 NRO。进任务检查实际的折射和遮挡。后续覆盖安装同一应用 ID 时使用同一签名。

## English

On a build computer, prepare the V1.0 universal standard ZIP, the matching full-effects build inputs, the [locally generated scene](full-effects.md#generate-the-shared-scene) and the [upstream Android Recomp 0.21.7 APK](https://github.com/morerokk/MHGURecomp/releases/tag/0.21.7). The standard ZIP supplies the gameplay and audio. The build inputs supply the full-effects NRO and native effects ARC. Bring your own MHGU 1.4.0 data. This path uses the matching ARM64 game library from the upstream APK.

1. Run the two PowerShell commands above from this repository. Use a fresh upstream 0.21.7 checkout for the Android build. The script stages the resources, enables the scene flags, sets the independent app ID `io.github.morerokk.mhgurecomp.iai.local` and copies `libmhgugame.so` from your upstream APK into the local build tree. At startup the custom APK extracts `iai_scene/` and `mods/iai_f40/romfs/` into the selected files folder.
2. Prepare the Android SDK with API 35 and Build Tools, NDK r27c, SDK CMake and Ninja, and JDK 17 or newer. In MSYS2 UCRT64, set `ANDROID_HOME` and `JAVA_HOME`, then run the `make` command above with your actual paths. The empty `GEN_SRC` uses the game library staged in step 1. The APK is written to `build-android/mhgurecomp.apk`. [Recomp 0.21.7 Android build documentation](https://github.com/morerokk/MHGURecomp/blob/0.21.7/docs/research/android.md)
3. Install the APK and select a separate files folder. Supply your own MHGU 1.4.0 data and a copied save. Enable only the full-effects Long Sword mod, look for its NRO under `mods/iai_f40/` in the log, and verify occlusion and refraction in a hunt. Sign subsequent updates for the same app ID with the same key.
