# Fun Billiards

[English](README.md)

**版本 0.1 · 早期开发**

**Made by BlueWingsMusic（羽翼深蓝）**

[下载最新版本](https://github.com/jerryuhoo/fun-billiards/releases/latest)

演示视频 · [YouTube](https://youtu.be/fMyk_atzV2Q) · [哔哩哔哩](https://www.bilibili.com/video/BV1SW1NzcECF/)

Fun Billiards 是用 JUCE 开发的台球式采样乐器和步进音序器。把撞击声变成打击乐、循环和过门，调整每次撞击的时序和音色，在插件中试听后，可以把成品拖进 DAW 作为 24 位立体声 WAV 使用。

| 模式 | 用途 |
| --- | --- |
| **Step Lane** | 编写球和鼓的节奏，编辑逐步效果，并插入可裁剪的 Break 片段。 |
| **Free Table** | 瞄准活动球或固定靶，利用真实碰撞轨迹生成录音。 |
| **Club Game** | 玩六球挑战，体验入袋音效、连击计分和本次会话最高分。 |

## 快速开始

1. 从源码构建，在 DAW 的 MIDI 轨上加载插件，或打开 Standalone。在 Ableton Live 中可从 **Plug-Ins → Blue Wings Music** 找到它。[从源码构建](#从源码构建)
2. 在 **Step Lane** 载入内置预设，或选 **Init Preset** 从空白 16 步开始。点播放即可循环。
3. 点选一颗球，编辑材质、音色库、音高、音量或声像。可以边播边调整。
4. 点 **Save Take** 把一轮保存到 **Take Tray**。用播放图标试听（正在运行的循环会在后台继续走），再用 **Drag WAV** 拖进音频轨或 Clip 槽。

## Step Lane 节奏台

**Grid** 可设为 1–16 步。**Division** 支持从全音符（1/1）到 1/128 音符的直拍、三连音（T）和附点（D）。在 4/4 拍中，16 步 1/16 直拍或 12 步 1/8 三连音都正好是一小节。Step Lane、Drum Rack 和 Break 共用这套时值。**Swing** 可在 50%–75% 调整，延后每对格子中的第二步。

- 左键点空格放球，点已有球进行选中。用网格下方的材质按钮选择要放置的音色，或更换已选球的材质。Shift + 点击应用当前材质，右键清除单格。**Clear** 清除当前可见格，缩短网格时会保留隐藏的步骤。
- **Semitones** 支持 −48 至 +48 半音，**Volume** 支持 −36 至 +6 dB。直接上下拖球也能调整音量，球越大代表音量越高。
- **Pan** 支持 L100 至 R100。声像偏左的球在中线上方，偏右的球在中线下方。双击 Pan 滑杆回中。
- 选球后可在 **Bank** 选择 **Rack、Material、Synth、Texture 或 Hybrid**。**Rack** 使用采样架的默认音色库和该材质的自定义采样。直接选内置库时，该球使用对应材质的内置音色。例如两个 Glass 球可以用不同的音色库。
- 选球后可在 **Rhythm** 选择 **Single**（单击）、**Triplet**（三连音）或 **Dotted**（附点）。三连音在当前步内平均触发三次，附点在步首和四分之三处触发。两种节奏都跟随 Swing 后的步长，循环总长度保持不变。
- 图案骰子可同时随机节奏与材质，也可只随机其中一项。用锁图标或 Option/Alt + 点击锁住球或空格。**Undo Roll** 恢复随机前的图案。
- **Break** 旁边的左右箭头每次循环平移一格。球、球的参数、逐步 FX、锁定和 Break 一起移动，鼓轨沿用原有拍位。跨过第 01 步的 Break 会连续播放。

右上角有 **Sync** 和 BPM 数字框。开启 Sync 时，数字框只读并显示宿主速度。宿主播放时会对齐下一条四分音符网格；宿主停着时可以立即起播试听。一旦循环在跟随宿主，宿主停走时也会暂停，跳拍和宿主循环回绕时会重新对齐。关闭 Sync 后，可以点击数字框输入 BPM，也可以按住上下拖动。循环过程中编辑图案或混音、调整手动 BPM，或者在开启 Sync 时调整宿主 BPM，都会更新当前循环，不会重新起播。

### Drum Rack 鼓轨

打开 **02 / Controls → Drums** 编辑 **Kick、Snare、Hat 和 Perc**。鼓轨使用同一套格数、分拍、BPM 和 Swing，同一步可以叠加多排。左键单击切换鼓点，左键拖动连续写入，右键拖动擦除。

用 **M / S** 静音或独奏 Balls、Drums 整组，也可以分别控制每个鼓轨和每种球材质。可同时独奏多轨，静音优先。**Save Take** 保存点击时的设置，即使循环还没更新到这一版。

### FX 效果

打开 **02 / Controls → FX**。选 **Global** 设置默认效果，或选某一步独立编辑。每步可叠加 Stutter、Reverse、Bit Crush、Ring Mod，并单独设定 Wet Mix 和 Reverse Timing。**Use Global** 恢复跟随全局，**Dry** 撤掉该步的效果。重复次数、分拍、碎化强度和 Ring 频率在共享设置中调整。

**Global** 中的 **Clear** 关闭全局效果并把全局参数恢复到默认值。**Bypass** 临时旁通 Step Lane 的实时效果，包括逐步 FX。再次点击即可恢复原有设置。

FX 骰子可随机全局、某一步或 **All occupied steps**。在逐步或批量模式中，点球可在 FX 菜单中选中对应步位。打开 **03 / Sample Rack** 后，紧凑的 FX 面板支持内部滚动。

### Break 片段

打开右侧 **Break** 标签，选 **Random rack (audio)** 或 **Take Tray** 中的录音。**Start** 和 **Through** 包含首尾两步。例如第 4–8 步会在第 4 步起播并在第 9 步之前截断。Break 替换区间内的球，鼓轨继续播放。

- 拖粉色区间中间可整体移动，拖两侧改变起止。点区间会在右侧打开 Break 设置，在 **01** 底部编辑这段的 **Volume** 和 **Pan**。点球即可切回该球的控件。
- 拖 **Source Slice** 中间可等长移动素材范围，拖手柄或改 **In / Out** 可裁剪。**Speed** 支持 0.25×–4×，随速度改变音高。**Reverse** 倒放所选切片。
- Break 骰子随机裁剪、速度和方向。左侧 **Break** 按钮切换启用和静音，静音时原有球步会接回循环。
- Break 是独立的立体声片段，有自己的音量、声像和静音。材质静音影响实时球声，不改变片段内容；独奏单轨时会隔离 Break，Balls 整组的 M/S 可以控制整段。
- Take 在后台载入，准备好才替换原来的 Break。Take 会保留完整音源，播放范围和裁剪只决定播放哪一段。
- 随机 Break 首次需要音频时生成，之后播放会复用同一份声音。**Random rack** 旁的圆箭头重新生成音源，使用现有区间和播放设置。裁剪、混音及所选 Take 或随机开球音频会随工程和用户预设保存。
- 音源旁的播放图标可单独试听 Break。调整裁剪、速度、倒放、音量和声像会即时生效。试听时正在运行的循环在后台继续走拍，试听结束后恢复可听。

### 预设

内置 **54 套预设**，分为 Original Fills、More Fills 和 Drum Grooves。鼓组使用 Velvet 808、Dust Room 和 Chrome Lab 三套音色。用预设菜单右侧的箭头浏览内置预设，播放时切换会从当前拍点接入。

**Init Preset** 清空球和鼓的 16 步图案，并重置效果和混音。可以继续用当前 BPM、Sync 设置和已导入的采样来编排。用预设菜单左边的保存图标将图案、效果、混音和自定义音频写入 `.fbpreset`，再通过 **Open preset file** 载入。

## Free Table 自由台

在 **Gameplay → Shot** 点台面瞄准，按住向后拉确定力度，松开击球。也可以在右侧直接调 Angle 和 Force 后按播放。用 **Gameplay → Table** 切换 **Moving Balls** 和 **Fixed Targets**。点击或拖动固定靶选中它，在右侧调 **Size**。每个靶的大小和位置都会随工程保存。**Solid** 会反弹母球，**Pass Through** 会在母球进入时发声。

- 点击 01 区的回转箭头，可恢复台面、击球、效果和速度的出厂设置。Step Lane、Club Game、采样和已录的 Take 都会保留。
- **Power Break** 用新球架开球。开球前可点选目标球，在 **Table** 中单独选择材质音色，并随工程保存。速度、弹性和滚动阻力共同决定碰撞轨迹。在 **Effects → Impact** 可选 **Mix、AM、Ring、FM** 来改变球间撞击音色。Key Mode 用于调节 FM 载波和共振尾音的调性。
- **Moving Balls** 的六个普通球袋均可落球。**Gameplay → Pockets → Pocket Sound** 会为落袋添加短促的声音，默认为关闭。叫袋可触发 **Cut、Ring 或 Suck** 结尾。Prism Gate 会给后续撞击染色，Capture Pocket 会把一击变成颗粒尾音。
- **Effects → Glitch** 为撞击加入切片重复、倒放、降采样与降位深或环形调制。**After Hit** 在撞击后倒放切片，**Suck-In** 在撞击前加入反向前吸。**Clear** 将 Glitch 恢复为默认值。打开 **Bypass** 后，新击球会跳过 Glitch，并保留其参数。
- **Effects → Fill** 可筛选撞击，压进半拍、1 拍、2 拍或 4 拍的引子。Groove 调整主要引子撞击的位置，**Reroll Tone** 可在同一轨迹上试听其他音色变体。

有可闻撞击的每杆会进入 Take Tray。宿主走带且开启 Sync 时，普通击球可对齐下一条 1/16 网格，Fill to Beat 的主落点会对齐小节起点。

## Club Game 六球挑战

移动鼠标瞄准，后拉松开或点 **Shoot** 击球。六颗球可以按任意顺序入袋。连进会累加得分，母球落袋扣 50 分。**New Rack** 开下一局并沿用本会话的最高分。该模式用独立的计分板和播放反馈。

## 采样与 WAV 导出

采样架的每种材质有 **10 个音色槽**，用左右箭头浏览。01–06 初始为内置音色，07–10 初始为空。选中空槽时，试听和实际播放都不发声。**Auto** 使用内置音色变体。点播放图标可试听当前音色。试听期间切换音色槽或替换该行的样本，会从头播放新音色。用文件夹载入所选槽，也可拖文件到这一行填充可用的用户槽。回转箭头清除该材质的自定义音色并恢复内置槽。

采样架提供 Material、Synth 和 Texture 音色，**Hybrid** 保留材质起音并混入电子尾声。Sample Rack 和 Drum Rack 支持 WAV、AIFF、FLAC、OGG 或 MP3，也可从能提供底层文件的 DAW 拖入。每个样本使用最多前三秒的单声道或立体声音频，槽位内容和当前选择都会随工程与用户预设保存。

**Take Tray** 在当前会话内存放 24 位立体声 WAV。**Keep Grid Start** 保留起始休止；仅含短 Break 时补齐网格尾部的静音，不截断自然尾声。**Trim to First Sound** 裁去前导静音并保留起音，不额外补尾部静音。用左右箭头翻页，用播放图标试听（正在运行的循环会在后台继续走），再用 **Drag WAV** 拖进工程。在 Ableton Live 中可用 **Collect All and Save** 把导入的 WAV 一起保存在工程里。

## 设置与更新

顶部齿轮可打开设置，查看版本和厂牌标志，也可用 **Impact Visuals** 开关撞击动画。**View Release** 可直接打开最新发布页。**Check for Updates** 手动检查版本，打开 **Check on Startup** 后可在启动插件界面时自动检查。新版本需要手动下载和安装。

## 从源码构建

需要 Git、CMake 3.22 或更新版本，以及支持 C++17 的编译工具链。默认构建会获取 JUCE 9.0.3 和固定版本的 CLAP 适配器。可用 `RICOCHET_JUCE_PATH` 和 `RICOCHET_CLAP_PATH` 指定本机源码。用 CMake 配置时可通过 `RICOCHET_BUILD_CLAP=OFF` 跳过 CLAP。

### macOS

安装 Xcode Command Line Tools 后，在仓库根目录运行以下命令。

```sh
bash ./build-macos.command
```

脚本按本机架构生成 AU、VST3、CLAP 和 Standalone。可用下列命令指定本机 JUCE，或把插件安装到当前用户目录。

```sh
RICOCHET_JUCE_PATH=/path/to/JUCE bash ./build-macos.command
bash ./build-macos.command --install
```

安装脚本会检查用户和系统插件目录里的已有副本。要替换本机构建时，可以先退出 DAW，把旧副本移出扫描目录，再运行安装脚本。安装后在 DAW 中重扫。

### Linux 和 Windows

CMake 提供 VST3、CLAP 和 Standalone 构建目标。Linux 需要安装 ALSA、FreeType、fontconfig、X11 和 libcurl 的开发库。

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release --parallel 4
ctest --test-dir build -C Release --output-on-failure
```

配置时可用 `-DRICOCHET_JUCE_PATH=/path/to/JUCE` 指定本机源码。产物在构建目录的 `RicochetFill_artefacts` 子目录。启用 `-DRICOCHET_INTEGRATION_TESTS=ON` 后可编译 `ricochet_smoke`，在图形会话中运行处理器和界面测试。[验证说明](Documentation/Verification.md)

推送代码会触发 GitHub Actions 的三平台构建。推送与 CMake 版本一致的 `v` 标签还会发布压缩包及 SHA-256 校验文件。macOS 的通用包面向 macOS 12 及以上，采用临时签名。

更新检查默认使用 `jerryuhoo/fun-billiards`。配置 CMake 时可用 `-DFUN_BILLIARDS_RELEASE_REPOSITORY=owner/repository` 指定其他公开发布仓库，设为空可以关闭更新入口。Linux 和 BSD 上的更新检查使用 libcurl。
