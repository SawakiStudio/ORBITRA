# Sawaki Studio · ORBITRA 1.7.0

**免费开源测试版 · macOS 12+ · Apple Silicon**

含 JUCE 的组合程序采用 GNU AGPL v3，允许使用、研究、修改及按许可再分发，不提供担保。下载完整发行包可同时获得二进制和对应源码。单独下载仓库源码时需先构建。

本版只有本地签名，未通过 Apple 公证。若 macOS 阻止打开，请勿关闭系统安全保护。

原名 Atmos Panner。新版保留 AU 标识 aufx / Atmp / WshP、原参数和预设文件夹。安装时旧版自动备份至 ~/Library/Application Support/Sawaki Studio/Backups，避免两个同标识 AU 同时注册。旧工程召回仍需在具体工程核实。虚拟 MIDI 端口改名为 ORBITRA Object，已绑定的控制器可能需重选输入。

![ORBITRA 三维界面](docs/ORBITRA/11-phrase.png)

**黑金界面** 使用 Sawaki Studio 提供的黄铜 W，产品名为独立绘制的矢量字标。Archivo 负责控件文字，JetBrains Mono 负责坐标和读数。两款字体的 SIL OFL 1.1 许可在 Assets/Fonts 和各插件包的 Contents/Resources 下。无需安装字体。

**Object 视图** 点 TOP VIEW 或 3D ROOM 切换，拖动时按起始高度编辑 XY，底部滑块与数字框调整起始位置和大小，右上角为运动后的实时坐标。右侧显示一周期的高度和进度。

**新增 [32 个乐句预设](Phrase_Bank.md)**，分为 VOCALS、RHYTHM、SPACE、TRANSITIONS 四组。

**OBJECT 直通模式**，支持 XY 俯视图、独立高度和大小、轨迹预览、CoreMIDI CC 20–23 发送。请先看 [Logic 映射与验证步骤](Logic_Object.md)。原生 Object 自动化录入仍待实机验证。

![对象控制](docs/ORBITRA/14-plan.png)

一个面向 Logic Pro 的三维声像定位插件（AU / Audio FX）。用一只可拖动的“声像对象”控制方位、仰角、距离、尺寸与空间感，并内置跟随宿主速度的 3D 自动化运动预设。

![ORBITRA 自动环绕声像](docs/ORBITRA/12-phrase.png)

> 这是一个独立的、受沉浸式对象声像启发的工具，不是 Dolby 官方产品，未获 Dolby 认证，也不会生成 Dolby Atmos 对象元数据 / ADM BWF。详见文末“边界与许可”。

## 一眼看懂

- **Logic 主目标**：标准 AUv2 `aufx` 音频效果，用户级安装，不需要管理员权限。
- **两种核心渲染**：立体声总线 = 算法双耳渲染；环绕总线 = 多声道 VBAP。
- **Logic 原生环绕格式**：7.1.4（12 声道）、7.1.2（10）、5.1.4（10）、5.1.2（8）、7.1（8）、5.1（6）。
- **可自动化**：13 个定位 / 运动参数 + 12 个通道 bypass 开关；Motion / Cycle / Depth 自动运动引擎。
- **逐通道 bypass**：点击 OUTPUT LEVELS 里的声道名称即可禁用该扬声器输出，能量自动重分配到剩余声道（v1.3.0）。
- **58 个自动化出厂预设 + 13 个定位预设**，共 71 个预设（其中 10 个是空间跳闪预设）。
- **17 种经典运动模式**：10 种平滑运动 + 7 种离散跳闪运动步进模式。
- **立体声输入不再混成单声道**：立体声轨的 L/R 作为同一对象的左右两个虚拟声源，一起移动或跳闪；可从立体声轨输出到立体声（双耳）或环绕总线。
- **可旋转的 3D 房间视图**：透视房间、听者、蓝色扬声器球、橙色对象与运动轨迹；拖空白旋转视角，滚轮缩放，对象旁实时显示 AZ / EL。
- **可保存 / 载入** `.atmos-panner` 预设文件；DAW 工程状态也会保存当前参数。

## 直接安装（Logic Pro）

构建好的 AU 位于 [dist-1.7.0/ORBITRA.component](dist-1.7.0/ORBITRA.component)；`scripts/install.sh` 会把它安装到 `~/Library/Audio/Plug-Ins/Components/ORBITRA.component`。

重新安装 / 更新：

```bash
# 先在终端进入解压后的 ORBITRA 文件夹
bash scripts/install.sh
```

脚本会复制 AU、检查本地签名并刷新 Audio Component 缓存。**请先退出 Logic Pro，安装完再打开。**

在 Logic Pro 中：

1. 新建或打开工程。
2. 在通道条的 **Audio FX** 插入槽里选择 **Audio Units → Sawaki Studio → ORBITRA**。
3. 如果没出现：`Logic Pro → Settings → Plug-in Manager → Rescan`，确认 Audio Units 分类已勾选。

可选安装独立试听程序（不会默认安装）：

```bash
ATMOS_INSTALL_APP=1 bash scripts/install.sh
```

它会复制到 `~/Applications/ORBITRA.app`。独立程序带音频设备设置，可直接试听和拖拽界面，不依赖 Logic。

## 在 Logic 里怎么用

### 立体声输入：保留 L/R 的立体声形状（v1.2.0）

- **单声道输入**：一个点声源，按中心位置做 VBAP / 双耳定位（原有行为）。
- **立体声输入**：L 和 R **不再相加成单声道**。左右声道变成同一个对象内的两个虚拟声源，分别位于运动中心的左右两侧：
  - 半宽 = `12° + 33° × SIZE`；默认 `SIZE 12%` 约 ±16°，`SIZE 0%` 仍有 ±12°，`SIZE 100%` 约 ±45°。
  - 两个虚拟声源共享中心的 Azimuth / Elevation / Distance / Motion，所以整个立体声形状会作为一个整体在空间里移动或跳闪。
  - 在环绕输出下，左、右虚拟声源分别做 VBAP 再相加；在双耳输出下，L/R 分别经过双耳渲染后相加。左右声道内容因此都被保留。
  - `SIZE` 在立体声输入时同时控制形状宽度和附加扩散：调小变窄（最低约 ±12°），调大变宽。若需要纯单声道点声源，请用单声道输入。
  - 多声道输入（例如 12 声道环绕轨输入）只取前两路，并按上述立体声形状处理。

因此，原本是立体声的轨道用 `Stereo → Surround` 输出到 7.1.2 / 7.1.4 时，不会再加插件后变成单声道；`SOUND FIELD` 标题旁会显示 `STEREO L+R`。

### 3D 房间视图：旋转、缩放与声像方向（v1.4.0）

`SOUND FIELD` 现在是一个可旋转的透视房间，而不是俯视圆盘：

- **橙色球**是经过 Motion 计算后的**实际声像位置**。它旁边的小标签实时显示 `AZ ±xx°  EL ±xx°`。
- 橙色球到听者的虚线是方向射线；球下方的竖线和地板上的阴影是它在房间高度/地板上的投影。
- **蓝色球**是当前输出布局的扬声器。球越亮表示此刻分到的能量越多；标签是扬声器短名（`L`、`C`、`Tsl`…）。被 bypass 的声道会变成红色斜线暗球。双耳模式下显示的是暗色的 7.1.4 参考扬声器位置。
- 青绿色细线是当前运动预设的完整循环轨迹；黄色小十字准星是 Motion Center（基础位置）。
- 听者头部在房间中央；拖动时相机和声像位置都不依赖 Logic 的窗口大小。

操作：

| 动作 | 结果 |
|---|---|
| 拖动**空白处** | 水平/垂直旋转相机（Yaw / Pitch） |
| 鼠标**滚轮** | 拉近 / 拉远相机（zoom） |
| **双击空白处** | 恢复默认视角（后方偏右、俯视 22°） |
| 拖动**橙色球** | 在同一距离的球面上移动基础位置；手动模式就是移动对象本身，自动模式会整体平移 Motion Center（Azimuth / Elevation 一起变化） |
| **双击橙色球** | 把中心复位到 Azimuth 0° / Elevation 0° / Distance 1.20 m |
| 右侧 **ELEV** 竖尺 | 仍然可以直接上下拖动设置基础仰角 |

对象距离用 **DISTANCE** 旋钮或宿主自动化设置（3D 视图的拖动只改方向，不再像旧俯视图那样同时改距离）。相机视角是每个插件窗口的界面状态，不写进工程文件；重新打开插件时回到默认视角。

![拖动空白处旋转后的 3D 房间视图](docs/ORBITRA/08-orbit-rotated-712.png)

### 立体声 / 耳机模式（Binaural）

把 ORBITRA 插在普通 **立体声** 通道条上（输出保持 Stereo）。这时插件是 2 进 2 出：

- 在 **SOUND FIELD** 3D 房间里拖动橙色对象：改变 Azimuth 和 Elevation（对象在同一距离球面上移动）；距离用 **DISTANCE** 旋钮。
- 右侧 **ELEV** 刻度上下拖动：Elevation（0° 耳平面，90° 正上方）。
- 对象在头部空间中的位置由 ITD、ILD/头影滤波、频谱线索、距离衰减与房间尾音算法合成。
- **ROOM**、**SIZE** 在双耳模式下听感最完整。建议使用耳机监听。

![双耳模式](docs/ORBITRA/01-manual-binaural.png)

### 7.1.4 环绕模式（普通 Surround 工程）

Logic 的普通环绕工程支持 7.1.4。以 Apple 当前 Logic 手册的 [环绕声格式说明](https://support.apple.com/en-cn/guide/logicpro/lgcp31f8f6e0/13.0/mac/27) 为准，操作通常是：

1. `File → Project Settings → Audio → General → Surround Format` 选择 **7.1.4**。
2. 把目标通道条的输出设为环绕（Surround）。
3. 在该通道条插入 **Audio Units → Sawaki Studio → ORBITRA**。在立体声通道上通常有 **Stereo → Surround** 版本；在环绕通道上选择 **Surround** 版本。请选带环绕 I/O 的那一项，而不是只在立体声总线运行的版本。
4. 插件左上角模式徽标显示 `7.1.4` 时，立体声输入会作为成对的左右虚拟声源，分别按 12 声道 VBAP 分配能量；单声道输入则按一个中心点声源处理。

![7.1.4 环绕模式](docs/ORBITRA/03-speakers-714.png)

### 7.1.2：Logic 的 Dolby Atmos 工程环绕床

Logic 的 Dolby Atmos 工程只允许 5.1、7.1、7.1.2 三种环绕床格式（见 [Apple 手册](https://support.apple.com/en-cn/guide/logicpro/lgcp47c1ef2c/10.8/mac/13.5)）。所以本插件在 Atmos 工程里会按 **7.1.2** 工作，不会变成 7.1.4。本插件也支持 **5.1.2**，供支持 5.1.2 布局的工程/宿主环境使用（它不是 Logic Atmos 工程的可选床格式）。

- 在 Dolby Atmos 工程中，把 Surround Format 设为 **7.1.2**。
- 在环绕效果槽里选择 **Stereo → Surround** 或 **Surround** 声道的 ORBITRA。
- 若插在环绕主通道上，请放在 Logic 的 **Dolby Atmos** 插件**之前**。Apple 文档说明：环绕主通道上插件的声道模式取决于它在 Dolby Atmos 插件之前还是之后。
- 此时 7.1.2 的高度声道使用顶侧对 **Tsl / Tsr**（±90°，仰角 45°），对应 CoreAudio / Logic 的 `Atmos_7_1_2` 布局。

![7.1.2 — Logic Atmos 床格式](docs/ORBITRA/05-logic-bed-712.png)

> 重要：本插件是**声像器 / 空间渲染器**，不是 Atmos 对象渲染器。它不会把音轨变成 Logic 的 Atmos 对象，也不生成 ADM/BWF。Logic 里的原生 Atmos 对象仍由 Logic 自带的 panner / Dolby Atmos 插件负责。你可以把本插件放在环绕床/环绕总线上，用它塑造 7.1.2 / 7.1.4 的声场。

### Object 轨道能不能用？

**能插在 Object 轨道的 Audio FX（音频效果）槽里，但它替代不了 Logic 的 3D Object Panner。**

根据 Apple 的 [Bed tracks and object tracks](https://support.apple.com/nl-nl/guide/logicpro/lgcp73f9b9ac/12.2/mac/15.6) 和 [3D Object Panner](https://support.apple.com/en-lamr/guide/logicpro/lgcp3f532b96/10.7.3/mac/11.0) 说明：

- Dolby Atmos 的对象轨道送给 Atmos 插件的只能是**单声道或立体声**信号；对象轨道的声像控制**固定是内置 3D Object Panner**（通道条输出显示为 `Object` / `3D Object Panner`），第三方 AU 不能替换它。
- 若把轨道输出从 `Object` 改为 `环绕声`，它就不再是 Atmos 对象，而变成环绕/床轨；7.1.2 / 7.1.4 的多声道 VBAP 输出只能在这样的环绕模式下出现。

1.5 版可按 [对象控制说明](Logic_Object.md) 尝试映射原生参数。以下是 RENDER 模式下的两种用法。

1. **在 Object 轨道上做双耳/空间宽度效果**：把输出保持为 `Object`（使用内置 3D Object Panner），在 `音频效果` 插入槽中添加 ORBITRA 的 Mono → Stereo / Stereo → Stereo 版本。此时插件运行在 `BINAURAL` 双耳模式，可给对象做房间感、双耳化或声场预处理；**对象真正的三维位置与对象自动化仍在 3D Object Panner 上设置**。本插件的 Azimuth / Elevation 不会写进 Atmos 对象坐标或元数据。
2. **把本插件当真正的多声道声像器**：把轨道设为环绕输出（`环绕声`），用 ORBITRA 的 Stereo → Surround / Surround 版本。在 Atmos 工程里得到 7.1.2 床；若一定要 7.1.4 的 12 声道 VBAP，需要另建一个**普通 Surround 工程**并把 Surround Format 设为 7.1.4（不要在 Dolby Atmos 工程里期待 7.1.4 模式）。

如果你需要的是「让这条 Object 在 Atmos 里按 Azimuth / Elevation 移动」，请直接自动化 Logic 的 3D Object Panner；本插件无法充当 Logic 的对象 Panner 或生成对象元数据。

### 界面细节

| 区域 | 操作 |
|---|---|
| SOUND FIELD（3D 房间） | 拖动橙色球改 Azimuth + Elevation；拖空白旋转视角；滚轮缩放；双击空白复位视角；双击橙色球回到中心并重置 Distance 1.20 m |
| 蓝色扬声器球 | 当前布局的实际声道方向；越亮分到能量越多；红色斜线 = 被 bypass |
| ELEV 竖尺 | 上下拖动设置 Elevation；双击回到 0° |
| DISTANCE / SIZE / GAIN / ROOM | 上下拖动旋钮或鼠标滚轮微调；3D 拖动不再改 Distance |
| MOTION / CYCLE | 选择运动模式与循环长度（1 / 2 / 4 / 8 / 16 小节） |
| DEPTH | 运动幅度；相位进度条在卡片底部随宿主播放位置移动 |
| 顶栏预设 | 选择 71 个出厂预设；`<` / `>` 逐个切换；`SAVE` / `LOAD` 读写 `.atmos-panner` |
| 输出电平 | 双耳时显示 L/R；环绕时显示当前布局的全部声道。LFE 永远不参与对象定位 |
| 输出通道名称按钮 | 点击 `L`、`C`、`Tfl` 等按钮可单独 **bypass / 恢复**该输出通道；红色划线 = 已 bypass |

在自动模式下，3D 视图里的**小十字准星**是 Motion Center（基础 Azimuth / Elevation / Distance）；拖动橙色球会按拖动增量整体移动这个中心，橙色对象继续围绕它运动。轨迹线是当前预设一个完整循环在 3D 房间里的投影。右上角状态会显示 `HOST SYNC`、`TRANSPORT STOPPED` 或 `FREE RUN`。

### DEPTH 的小提示

- Figure Eight、Left/Right、Elevation Ride、Diagonal Sweep、Random Drift、Wide Swing：DEPTH 直接缩放偏移幅度，调到 0% 时停在中心。
- Orbit、Overhead Orbit、Front/Back Overhead、Spiral 这类“轨道”本身有固定路径；DEPTH 主要控制它们的**高度/距离**摆动。想完全静止，请把 MOTION 设为 `OFF - MANUAL`。
- 7 个跳闪模式（CORNER JUMPS 等）同样用 DEPTH 缩放跳幅，100% 是完整跳跃；想改变“跳得多快”请调 `CYCLE`，DEPTH 不是速度。

### 每个通道的 Bypass（不想要它出现在某个喇叭上）

在底部 **OUTPUT LEVELS** 条里，声道名称本身就是可点击的按钮。例如 `7.1.2` 模式下有 `L R C LFE Ls Rs Lrs Rrs Tsl Tsr`：

- 点击某个声道名称 = **bypass 该输出通道**，按钮变红并画斜线；再点一次恢复。
- bypass 后，插件会把该通道从声像分配中移除，并把剩余能量重新归一化到仍启用的扬声器。
- 如果原本的能量全在被 bypass 的通道上（比如一个正中心的对象只落在 `C` 上），会把能量按角度邻近分配给其余扬声器，通常主要是 `L` / `R` 等，**不会整个插件静音**。只有所有可用扬声器都被 bypass 时才会静音。
- 多声道声道名称会随布局变化（如 `Tfl` 在 7.1.2 下显示为 `Tsl`）。`LFE` 本身始终不参与对象声像，所以按钮是禁用的。
- 双耳模式也会显示 `L` / `R` 两个按钮，点击会直接关掉对应监听耳的输出（这是输出静音，不做重分配）。
- 每个 Bypass 也是宿主参数：`Bypass Ch 1` … `Bypass Ch 12`，可在 Logic 自动化里开关；它们默认关闭。
- Bypass 是**路由式开关**：随工程状态和 `.atmos-panner` 预设文件保存；**切换出厂预设不会重置它**，方便你固定一套扬声器排除设置后继续切换运动预设。其他 9 个参数改变才会让预设栏显示 `CUSTOM / EDITED`。

![bypass 中心声道：C 已静音并重新分配给其它声道](docs/ORBITRA/07-bypass-centre-712.png)

## 自动化预设

运动引擎在播放时由 Logic 的 **PPQ 播放位置**驱动，所以会跟随工程 BPM 改变速度；停止状态是否冻结取决于宿主是否继续提供 PPQ（界面右上角显示 `HOST SYNC` 或 `FREE RUN`）。内部按 4/4 的“每小节 4 个四分音符”计算小节长度（非 4/4 拍号下相当于固定的四分音符循环周期）。独立程序没有宿主 PPQ 时以 120 BPM 自由运行。

### 17 种经典运动模式

| MOTION | 运动特征 |
|---|---|
| OFF - MANUAL | 手动；没有自动轨迹 |
| ORBIT | 每周期完整 360° ；带轻微仰角/距离呼吸 |
| FIGURE EIGHT | 左右 8 字 + 上下 8 字叠加 |
| LEFT / RIGHT | 左右摆钟 |
| FRONT / BACK OVERHEAD | 从前经头顶到后，再经头顶回到前 |
| ELEVATION RIDE | 从基础仰角升到 90° 再回落 |
| OVERHEAD ORBIT | 在 55° 仰角附近的高空环绕 |
| SPIRAL | 每周期两圈，同时爬升并改变距离 |
| DIAGONAL SWEEP | 方位与俯仰相差 90° 的斜向椭圆扫描 |
| RANDOM DRIFT | 三个谐波叠加的循环随机漂移 |
| WIDE SWING | 大摆幅左右 + 高度/距离反相摆动 |
| CORNER JUMPS | 8 点离散跳；在对角 / 高位 / 后方之间保持后快速切换 |
| LEFT / RIGHT SNAP | 8 点离散左右跳闪，带高度与距离翻转 |
| TOP / DOWN SNAP | 8 点地板 ↔ 顶部交替闪跳，偶尔甩到后方 |
| TELEPORT | 16 个确定性“随机”空间点依次瞬移 |
| STAIR HELIX | 8 点顺时针跳升的楼梯螺旋 |
| STROBE | 16 步高速四点频闪（左右 × 上下） |
| DOUBLE-TAP FLASH | 16 步成对闪烁：A-B-A-B 后跳到下一对 |

### 71 个出厂预设

**乐句自动化（32）** 见 [完整列表和使用建议](Phrase_Bank.md)。

**定位预设（13）**

`INIT - CENTRE` · `10 O'CLOCK` · `2 O'CLOCK` · `HARD LEFT` · `HARD RIGHT` · `REAR LEFT` · `REAR RIGHT` · `OVERHEAD` · `TOP FRONT LEFT` · `WIDE & DIFFUSE` · `FAR ROOM` · `INTIMATE CENTRE` · `BACK WIDE`

**原版自动化预设（26，含下方 10 个跳闪预设）**

`AUTO - ORBIT / 4 BARS` · `AUTO - ORBIT / 2 BARS` · `AUTO - ORBIT / 8 BARS` · `AUTO - FIGURE EIGHT / 4 BARS` · `AUTO - FIGURE EIGHT / 2 BARS` · `AUTO - LEFT / RIGHT / 2 BARS` · `AUTO - LEFT / RIGHT / 4 BARS` · `AUTO - FRONT / BACK / 4 BARS` · `AUTO - FRONT / BACK / 8 BARS` · `AUTO - ELEVATION RIDE / 4 BARS` · `AUTO - OVERHEAD ORBIT / 4 BARS` · `AUTO - SPIRAL / 8 BARS` · `AUTO - DIAGONAL SWEEP / 4 BARS` · `AUTO - RANDOM DRIFT / 8 BARS` · `AUTO - RANDOM DRIFT WIDE / 16 BARS` · `AUTO - WIDE SWING / 2 BARS`

**空间跳闪 / 步进预设（v1.1.0 新增 10 个）**

`AUTO - CORNER JUMPS / 2 BARS` · `AUTO - CORNER JUMPS / 4 BARS` · `AUTO - LEFT / RIGHT SNAP / 1 BAR` · `AUTO - TOP / DOWN SNAP / 2 BARS` · `AUTO - TELEPORT / 2 BARS` · `AUTO - TELEPORT / 4 BARS` · `AUTO - STAIR HELIX / 4 BARS` · `AUTO - STROBE / 1 BAR` · `AUTO - STROBE / 2 BARS` · `AUTO - DOUBLE-TAP FLASH / 2 BARS`

这些跳闪预设不是平滑轨迹：它们在一个位置**保持**，然后只用一步的约 10–12% 时间**快速跃迁**到下一个位置；其余时间停住。这样比生硬的瞬时切入更不容易爆音，但仍然听感是“跳”而不是“飘”。每一步的落点由预设决定，由 `CYCLE` 控制快慢，`DEPTH` 缩小跳跃幅度（100% 为完整跳幅）。`1 BAR` 是最快的设置；STEP 预设的 8 步 / 16 步在一个周期内完成，具体步长可看 MOTION 下方说明。

![跳闪模式：TELEPORT / 2 BARS，7.1.2 环绕](docs/ORBITRA/06-jump-teleport-712.png)

预设同时设置 Motion / Cycle / Depth 与基础位置等参数。选择预设后手动改任何定位 / 运动参数，预设栏会显示 `CUSTOM / EDITED`。Bypass 开关保持独立，不随出厂预设改变。

### 用 Logic 自身的自动化曲线

25 个参数暴露给宿主的自动化通道（轨道自动化）：13 个定位 / 运动参数，加上 12 个 Bypass Ch 开关。

| 参数 | 范围 | 默认 | 说明 |
|---|---|---|---|
| Azimuth | −180° … +180° | 0° | 0° 正前，+90° 正右，−90° 正左 |
| Elevation | 0° … +90° | 0° | 0° 耳平面，+90° 正上方 |
| Distance | 0.5 … 5.0 m | 1.20 m | 距离衰减 + 空气吸收 + 房间送量 |
| Size | 0 … 100% | 12% | 邻近声像扩散；立体声输入时还控制左右立体声形状的角宽度（12°…45° 半宽） |
| Gain | −24 … +12 dB | −1.0 dB | 对象增益 |
| Room | 0 … 100% | 16% | 仅双耳模式的混响量；环绕模式下旋钮变暗 |
| Motion | 0 … 17 | OFF - MANUAL | 内置运动模式索引（见上表） |
| Cycle | 1 / 2 / 4 / 8 / 16 bars | 4 bars | 自动运动一个完整周期的小节数 |
| Depth | 0 … 100% | 100% | 自动运动幅度 / 高度与距离摆动 |
| Bypass Ch 1 … 12 | Off / On | Off | 逐个关闭输出通道 1…12（对应的实际扬声器名称见 OUTPUT LEVELS）；不随出厂预设重置 |

可以在 Logic 轨道自动化里直接画 Azimuth / Elevation / Distance，也可以自动化 Motion 或 Depth 来实时切换自动运动。参数的显示值使用 `°`、`m`、`dB`、`%` 单位。

## 环绕布局与声道顺序

| 模式 | 输出声道数 | 声道顺序（从 0 开始） |
|---|---|---|
| Binaural | 2 | L, R |
| 7.1.4 | 12 | L, R, C, LFE, Ls, Rs, Lrs, Rrs, Tfl, Tfr, Trl, Trr |
| 7.1.2 | 10 | L, R, C, LFE, Ls, Rs, Lrs, Rrs, Tsl, Tsr |
| 5.1.4 | 10 | L, R, C, LFE, Ls, Rs, Tfl, Tfr, Trl, Trr |
| 5.1.2 | 8 | L, R, C, LFE, Ls, Rs, Tsl, Tsr |
| 7.1 | 8 | L, R, C, LFE, Ls, Rs, Lrs, Rrs |
| 5.1 | 6 | L, R, C, LFE, Ls, Rs |

- 输入总线支持 mono、stereo，以及上述任一环绕布局；**对象输入只取前两个输入声道**：单声道输入是点声源；双声道输入把 L/R 作为同一个对象的左右立体声形状（不相加）；环绕输入只使用前两路。
- **LFE 始终静音**：在沉浸式对象声像里 LFE 是 bed/低频管理通道，不是对象声像目的地。环绕输出中的 LFE 通道会被写 0。
- 7.1.4 / 5.1.4 的顶部声道是 Tfl / Tfr / Trl / Trr（前/后顶，45° 仰角）。
- 7.1.2 / 5.1.2 的顶部声道是 Tsl / Tsr（顶侧对，±90°、45° 仰角）。
- 没有高度声道的 7.1 / 5.1 使用 2D 相邻扬声器 VBAP；有高度但覆盖不完整的旧格式（如 5.1.4/5.1.2 的部分顶部方向）会平滑折叠到最近的可用扬声器。
- Logic 的 Dolby Atmos 工程中，环绕床格式可选 7.1.2 / 7.1 / 5.1；普通 Surround 工程可选择 7.1.4 获得完整 12 声道，也可用 5.1.2 等其它格式。

## 算法与实现

| 模块 | 文件 | 做法 |
|---|---|---|
| 空间数学 / 布局表 | [Source/dsp/SpatialMath.h](Source/dsp/SpatialMath.h) | 布局和 14 个规范扬声器坐标 |
| VBAP | [Source/dsp/VBAP.cpp](Source/dsp/VBAP.cpp) | 每个环绕布局独立做球面凸包三角剖分；无高度布局用相邻方位 2D VBAP。SIZE 用多方向能量叠加做局部扩散 |
| 双耳渲染 | [Source/dsp/BinauralRenderer.cpp](Source/dsp/BinauralRenderer.cpp) | Woodworth ITD、随侧向角变化的双耳电平/头影高频搁架、俯仰/后方频谱线索、空气吸收、`juce::Reverb` 尾音；SIZE 用三个去相关虚拟源 |
| 运动引擎 | [Source/dsp/MotionEngine.cpp](Source/dsp/MotionEngine.cpp) | 周期函数叠加、相位来自宿主 PPQ，所有模式可无缝循环 |
| 实时处理 | [Source/PluginProcessor.cpp](Source/PluginProcessor.cpp) | 16 样本控制块；参数平滑；布局相关 PDC：双耳 0.5 ms，环绕 0 ms |
| 界面 | [Source/ui/](Source/ui/) | 自绘深色界面、3D 声场、拖拽、实时表头、预设与文件保存 |

双耳模型是轻量的确定性算法模型，不是个性化或测量得到的 HRTF，也没有头部追踪、双耳房间脉冲响应数据库。对以监听/混音判断为目的的工作，应结合自己用监听耳机和环绕系统实际试听后再决定。

## 1.7 验证

32 项离线测试、编辑器截图、3D 与俯视图拖动、已安装 AU 的 auval 和 CoreAudio 测试通过。未验证旧 Logic 工程召回和原生 Object 自动化录入。VST3 和独立版已签名，未做宿主实测。

## 从源码构建

需要 macOS 12+、Xcode Command Line Tools（clang）、git、python3（用于在缺少 CMake 时自动安装本地 CMake）。当前构建使用 JUCE 9.0.7。

```bash
# 先在终端进入解压后的 ORBITRA 文件夹
bash scripts/build.sh
```

脚本会：

1. 优先解压随包附带的 JUCE 9.0.7 源码到 `.build/deps/JUCE`；
2. 在 `.build/cmake-build` 配置并编译 AU、VST3、Standalone、测试/快照工具；
3. 把三个 bundle 复制到 `dist-1.7.0/` 并做 ad-hoc `codesign --force --deep --sign -`。

当前 `dist-1.7.0/` 里的二进制为 **arm64 单架构**（Apple Silicon）。未构建 AAX、VST2 或 Windows 版本。VST3 是随附构建产物；本项目的验证重点是 Logic 使用的 AU。

## 边界与许可

- **不是 Dolby Atmos 渲染器**：不创建对象元数据、不写 ADM/BWF、不做 Dolby 认证的 HRTF/双耳渲染，也不替代 Logic 的 Dolby Atmos 插件。名字和界面中的“ORBITRA”只表示其受沉浸式对象声像启发，与 Dolby Laboratories 无关联、未获其认可。
- **不能替代 Logic 的 3D Object Panner**：Object 轨道固定在输出槽使用内置 3D Object Panner；本插件作为 Audio FX 插入 Object 轨道时可选择 OBJECT 直通或立体声双耳渲染，对象坐标与元数据仍由 Logic 决定。
- **每个实例处理一个声源对象**：立体声输入把 L/R 作为该对象内的立体声形状（不再相加）；12 声道输入只用前两路；不是多对象 / 多轨声像器。
- **立体声形状的最小宽度约 ±12°**：即使 SIZE 为 0% 也不会退化成完全单声道点源；需要点声源时请使用单声道输入。
- **LFE 不参与定位**；ROOM 只影响双耳模式。
- **许可**  本次发行的组合程序按 [GNU AGPLv3](COPYING) 分发。原项目 MIT 声明见 [LICENSE](LICENSE)，其他许可见 [第三方说明](THIRD_PARTY_NOTICES.md)。

## 相关文件

- 安装 / 卸载：[scripts/install.sh](scripts/install.sh)、[scripts/uninstall.sh](scripts/uninstall.sh)
- 构建：[scripts/build.sh](scripts/build.sh)
- 自动验证：[scripts/validate.sh](scripts/validate.sh)
- 测试：[Tests/PluginTests.cpp](Tests/PluginTests.cpp)、[Tests/AUCoreAudioHost.cpp](Tests/AUCoreAudioHost.cpp)、[Tests/HostValidation.cpp](Tests/HostValidation.cpp)
- 预设：[Source/FactoryPresets.cpp](Source/FactoryPresets.cpp)、[Source/dsp/MotionEngine.cpp](Source/dsp/MotionEngine.cpp)
- 快照：[Tests/RenderSnapshots.cpp](Tests/RenderSnapshots.cpp)
