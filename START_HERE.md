# Sawaki Studio · ORBITRA 1.7.0 免费开源测试版

适用于 Apple Silicon Mac，macOS 12 或以上。AU 已通过开发机 auval，其他环境仍需测试。本地签名，未经 Apple 公证。请勿关闭系统安全防护。

**Logic Pro** 先退出 Logic。完整解压发行包，在包含此文件的目录打开终端，运行 `bash scripts/install.sh`。脚本会备份旧版用户 AU，安装新版并刷新当前用户的 AU 注册信息。重新打开 Logic，选择 Audio FX → Audio Units → Sawaki Studio → ORBITRA。

**VST3 和独立版** 位于 dist-1.7.0。VST3 可复制到 ~/Library/Audio/Plug-Ins/VST3/，独立版可复制到 ~/Applications/。两者未做完整宿主验证。

**已知限制** 不提供 Dolby 认证或 ADM 导出。MIDI 控制映射需要自行设置，Logic 原生对象写入尚未验证。参阅 README.md、Logic_Object.md 和 Phrase_Bank.md。

**开源许可** 含 JUCE 的组合程序按 GNU AGPL 第 3 版提供，不提供担保。详见 COPYING、LICENSE 和 THIRD_PARTY_NOTICES.md。完整对应源码与编译步骤同包提供，见 Source、Assets、scripts、vendor、CMakeLists.txt 和 BUILD.md。修改及再分发时请遵守相关许可。
