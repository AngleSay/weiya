# WeiYa

> 面向 Windows 10 / 11 的本地磁盘清理与自启管理工具，支持整机多磁盘扫描，不限盘符数量。C++17 + Qt6 Widgets 编写，界面采用 Fluent / Win11 风暗色主题：深板岩卡片、细分描边、统一圆角与字号层级，主色用于主按钮、导航选中态与进度条，内置晴空蓝 / 墨绿 / 紫金 / 石墨青四套主题色预设可切换。

[![Language](https://img.shields.io/badge/language-C%2B%2B17-blue.svg)](https://en.cppreference.com/w/cpp)
[![Qt](https://img.shields.io/badge/Qt-6-green.svg)](https://www.qt.io/)
[![Platform](https://img.shields.io/badge/platform-Windows%2010%2F11-lightgrey.svg)](#)
[![License](https://img.shields.io/badge/license-MIT-orange.svg)](LICENSE)

## 功能概览

- **细分类扫描**：31 个细分类可独立勾选，扫描与分布图都按细分类聚合；取消勾选的分类不参与扫描。
- **磁盘范围选择**：默认扫描全部磁盘，可在下拉中切换到任意单个盘符；分布图磁盘筛选与扫描范围一致。
- **占用分布图**：环形饼图支持「按大类 / 按子类 / 按磁盘」三维切换，可单独筛选各盘符；0 字节条目（如空目录）在图例中单独标注，不参与扇区绘制。
- **闲置文件分析**：类比 JVM 新生代 / 老年代思路，按最近使用时间把文件划分为近期活跃、低频使用、久未使用、长期闲置四代。
- **系统与品牌识别**：采集系统版本、整机制造商 / 型号并归类厂商系（如小米/红米、联想、华为等）；厂商自家配套进程（驱动 / 控温 / 控制中心）标记为谨慎，不误杀。
- **进程与启动项管理**：枚举后台进程与开机自启项（注册表 Run/RunOnce、启动文件夹、计划任务、系统服务），读取 StartupApproved 标注任务管理器已禁用项，给出必要性建议（含文件公司名），支持结束进程树、可逆禁用启动项，以及可开关的实时防护轮询。
- **文件检索**：内存文件名索引（只存元数据、不读文件内容），后台重建一次后搜索全部在内存完成；支持关键词子串、`*`/`?` 通配，按盘符 / 类型 / 大小区间 / 修改时间 / 扩展名过滤与排序，低内存、高响应。
- **软件管理**：枚举注册表 Uninstall 键，展示已安装软件的名称、版本、发布者、安装位置与日志 / 缓存 / 配置目录线索（含 JetBrains 等位于用户目录下的开发工具），支持打开目录、复制路径；优先调用官方静默卸载命令，回退交互式卸载向导，并在卸载后清理残留（注册表卸载项、缓存 / 配置目录、开始菜单快捷方式、开机启动项），个人文档 / 桌面 / 下载等目录不受影响。
- **外观设置**：四套主题色预设（色板直选）与纯色 / 图片背景切换（分段控件），迷你窗口实时预览，配置持久化、重启自动恢复。
- **个人资料面板**：集中展示浏览器书签、保存密码、Cookie、聊天记录与工作文档，支持查看、定位、打开、复制路径、手动删除与导出清单；这些数据永不参与自动清理。
- **清理历史**：每次清理自动记录时间与释放空间，支持查看、导出 CSV 与清空。
- **命令行模式**：`--scan` / `--clean` / `--json` / `--out` 等参数支持脚本化扫描与静默清理。
- **百宝箱**：特色功能合集，内容超出时右侧可纵向滚动。「手机号生成器」按移动 / 联通 / 电信 / 广电号段随机生成 11 位占位手机号，支持运营商多选、批量去重、复制全部与导出 CSV；「身份证生成器」按省份 / 出生日期 / 性别规则随机生成 18 位占位身份证号（校验位按国标计算），支持性别与年龄区间选择、批量去重、复制全部与导出 CSV；「Hosts 管理」支持多套本地 / 远程 hosts 方案多选启停、规则增删改、在线拉取、导入导出与写入前自动备份；「防火墙与远程访问」查看防火墙配置文件与远程桌面状态、枚举并启停入站端口规则、新增端口放行；「连接排查」枚举 TCP / UDP 端点与占用进程并按地址 / 端口 / 进程过滤；「系统优化」性能 / 隐私 / 外观分组 HKCU 开关；「系统维护」DNS 缓存 / 图标缓存 / 资源管理器等一键修复；「文件占用」基于 Restart Manager 定位占用进程；「消息防撤回」为 QQ / 微信安装防撤回补丁，对方撤回后消息仍保留，支持微信多开补丁，打补丁前自动检测目标进程、原子写入 + 备份清单 + 一键还原。

## 截图

> 界面截图待补充（暗色 Fluent 风主窗口），图片放在 `docs/screenshots/` 目录。

| 主窗口 | 占用分布图 | 进程与启动项 |
|---|---|---|
| ![主窗口](docs/screenshots/main.png) | ![占用分布图](docs/screenshots/pie-chart.png) | ![进程与启动项](docs/screenshots/processes.png) |

## 细分类一览

| 细分类 | 说明 | 默认勾选 |
|---|---|---|
| 空文件夹 | 完全为空的目录 | 是 |
| 临时文件 | 用户/系统临时目录（%TEMP%、%TMP%、Windows\Temp） | 是 |
| 预读取缓存 | Windows\Prefetch | 是 |
| 系统日志 | CBS 日志等 | 是 |
| 崩溃转储 | Minidump、CrashDumps、Memory.dmp | 是 |
| 缩略图缓存 | thumbcache_*.db | 是 |
| 回收站 | $Recycle.Bin 内容 | 是 |
| Chrome 缓存 | Cache、Code Cache、GPUCache、Service Worker 缓存 | 是 |
| Edge 缓存 | 同上，Edge 各 Profile | 是 |
| Firefox 缓存 | Firefox 各 Profile 的 cache2 网络缓存与 startupCache | 是 |
| Update 缓存 | Windows Update 已安装更新的下载缓存（SoftwareDistribution\Download） | 是 |
| 开发缓存 | npm / pip / gradle / maven / yarn / go / uv / pnpm / bun / cargo / nuget / huggingface 等可再生依赖与构建缓存 | 是 |
| 失效快捷方式 | 桌面、开始菜单中目标已不存在的 .lnk | 是 |
| 聊天缓存 | 微信 / QQ / 企业微信账号目录下的可再生缓存子目录（不含消息库） | 是 |
| 站点数据缓存 | 浏览器 Local Storage / IndexedDB / Service Worker 数据库等可再生站点数据（不含 Cookies / 密码 / 书签） | 是 |
| 注册表孤儿项 | 卸载后残留的 Uninstall 注册表项线索（程序文件已不存在）；清理前自动导出 .reg 备份 | 否 |
| 隐私痕迹 | 最近打开的文档 / 访问记录快捷方式，人工勾选清理 | 否 |
| 大文件 | >200MB 文件按大小倒序，人工判断 | 否 |
| 重复文件 | 大小分组后「64KB 头部 SHA-256 预筛 + 全量哈希确认」，每组保留原件 | 否 |
| 近期活跃 | 近 30 天内使用过的文件 | 否 |
| 低频使用 | 30–90 天未使用 | 否 |
| 久未使用 | 90–180 天未使用 | 是 |
| 长期闲置 | 180 天以上未使用 | 是 |
| 已安装软件 | 安装目录 / 用户目录下的程序线索 | 否 |
| 代理/更新类 | agent、更新代理、助手、托盘等可禁用候选进程 | 是 |
| 系统进程 | 系统关键 / 安全软件进程，不建议结束 | 否 |
| 用户进程 | 普通用户进程，由人工判断 | 否 |
| 注册表启动项 | HKCU / HKLM / WOW6432 的 Run 与 RunOnce 开机启动项，标注 StartupApproved 禁用状态 | 是 |
| 启动文件夹项 | 开始菜单启动文件夹中的快捷方式 | 是 |
| 计划任务 | Task Scheduler 中具备启用触发器的任务，标注已禁用状态 | 是 |
| 系统服务 | 自动启动（Start=2）的 Win32 服务 | 是 |

> 浏览器缓存只清可再生目录，书签（Bookmarks）、密码库（Login Data）、Cookies、扩展设置均不在清理范围。Chromium 系浏览器（Brave、Vivaldi、360 极速、QQ 浏览器、Opera 等）的缓存目录结构与 Chrome 同构，已纳入「Chrome 缓存」细分类覆盖。

## 外置清理规则

除内置默认规则外，扫描目标可通过可执行目录下的 `config/junk-rules.json` 追加，**无需改代码、重新编译**：

- 每条规则含 `path`（支持 `%VAR%` 环境变量）、`nameFilter`、`description`、`sub`、`recursive`；
- `sub` 取值对应程序内细分类（如 `UpdateCache`、`DevCache`、`BrowserChrome`）；
- 配置缺失或解析失败时回退内置默认规则；内置与外置指向同一目录时按路径自动去重。
- 同一文件的 `thresholds` 节可覆盖扫描阈值（大文件 / 重复文件 / 闲置分代 / 软件收录条数），非法值与缺项自动回退程序默认，字段见仓库内 `config/junk-rules.json` 示例。

内置兜底规则集中在 `src/common/junkrules.cpp`，外置配置解析在 `src/common/ruleconfig.cpp`。

## 闲置文件分析（类比 JVM 分代）

参考 JVM 新生代 / 老年代的思路，按「最近使用时间」把文件划分成四代：近期活跃、低频使用、久未使用、长期闲置。时间取值优先用文件最后访问时间，不可用时退回最后修改时间；分代阈值、最小收录体积与收录条数均可在扫描器参数中调整。表格新增「最近使用」列，直观展示每个文件的使用时间。

## 占用分布图

扫描前可在磁盘下拉选择**全部磁盘**或任意单个盘符，扫描范围与分布图筛选一致。扫描完成后，右侧环形饼图支持三种维度切换：**按大类 / 按子类 / 按磁盘**；图例列出名称、大小与百分比；**0 字节条目（如空目录）单独分组标注**，不参与饼图扇区绘制，中心显示可清理总量。

## 进程与启动项管理

- **进程枚举**：列出当前后台进程的 PID、镜像路径、内存占用、文件公司与必要性建议；顶部展示系统版本与整机品牌机型（归类厂商系）。
- **建议级别（启发式）**：
  - *建议保留*：系统关键进程与安全软件，受保护不允许结束；
  - *可禁用*：agent、更新代理、助手、托盘等自启候选；
  - *谨慎判断*：未知 / 普通用户进程，以及厂商自家配套进程（驱动 / 控温 / 键鼠 / 控制中心），由人工决定，避免误杀。
- **结束进程**：勾选进程后一键结束整棵进程树（子进程一并退出，避免被守护重启）；建议保留类自动跳过并写入日志。
- **启动项识别**：注册表 Run / RunOnce 键、启动文件夹、计划任务（Task Scheduler COM 枚举）、自动启动的系统服务；同时读取 StartupApproved 存储，标注被任务管理器禁用的项。
- **禁用启动项**：注册表 Run 项移除对应值；启动文件夹项移入备份目录（`AppData/Roaming/WeiYa/disabled-startup`）；计划任务执行禁用（定义保留）；服务将 Start 改为禁用并把原值写入备份文件，以上均可恢复。
- **实时防护**：开启后每 4 秒轮询一次进程，发现「可禁用」候选自启即结束并记录日志；系统关键与未知进程不自动处理。

## 百宝箱

特色功能合集，首个功能为 **QQ / 微信消息防撤回**：

- **支持范围**：微信 3.x（WeChatWin.dll）、微信 4.x（Weixin.dll）、QQ NT（wrapper.node）；功能分类（防撤回 / 多开）按补丁数据动态展示，微信多开可在勾选后一并安装。
- **安装路径发现**：注册表（Uninstall 键）+ 默认安装目录 + 版本子目录自动探测，也可手动指定。
- **打补丁流程**：进程占用检查（微信 / QQ 运行中则阻止）→ 特征码匹配（0x3F 通配，Boyer-Moore 定位 + 全串校验）→ 备份（`.weiya.bak` + 版本 / SHA1 清单）→ **原子写入**（临时文件 + `ReplaceFileW`，避免中途崩溃损坏 DLL）→ 写入后自动校验，失败自动回滚。
- **还原备份**：随时还原；当前文件与备份版本不一致时拒绝还原，防止误操作。
- **补丁信息**：多镜像源自动轮换获取，本地缓存离线可用，「获取最新补丁信息」手动刷新。
- 注意：操作前请退出目标应用；安全软件可能拦截 DLL 修改，放行即可；应用更新后需重新安装补丁。

### 手机号生成器

- 按 **中国移动 / 中国联通 / 中国电信 / 中国广电** 号段随机生成 11 位占位手机号，可用于测试数据填充 / 表单占位。
- 支持运营商多选、数量 1–1000 批量生成；批次内与历史结果统一去重，一键复制全部，可导出带 UTF-8 BOM 的 CSV（序号、号码、运营商、导出时间）。
- 号段表不含虚拟运营商与卫星 / 物联网专用号段，134 号段自动排除 1349 卫星号；号码仅为随机占位，不对应任何真实实名用户。

### 身份证生成器

- 按 **省份 / 出生日期 / 性别** 规则随机生成 18 位占位身份证号，校验位按 GB 11643 国标计算，可用于测试数据填充 / 表单占位。
- 支持性别（随机 / 男 / 女）与年龄区间选择、数量 1–1000 批量生成；批次内与历史结果统一去重，一键复制全部，可导出带 UTF-8 BOM 的 CSV（序号、身份证号、省份、出生日期、性别、导出时间）。
- 号码仅为随机占位，不对应任何真实实名用户，请勿用于实名、开户等真实场景。

### Hosts 管理

- 对齐 SwitchHosts，支持多套 **本地 / 远程** hosts 方案与**分组树形折叠归类**，方案可在分组间**拖拽归组**，方案拖空后对应分组自动清理；勾选启用的方案会合并写入系统 hosts，可组合多套方案搭建复杂环境。
- 规则支持增删改与逐条启停，`Ctrl + /` 或「切换注释」按钮快速注释 / 取消注释当前行；规则表按 IP / 域名 / 注释分列语法着色，未启用条目自动淡化；远程方案可从 URL 在线拉取并显示上次拉取时间，可按分钟间隔**定时自动刷新**，启动后自动拉取到期方案一次；方案可导出为 JSON 备份，也可直接导入本地 hosts 文本文件追加规则。
- 写入系统 hosts 前自动备份原文件，可一键刷新 DNS 缓存；内置 IPv4 / IPv6 与域名合法性校验，方案配置持久化到应用数据目录。
- 主窗口驻留**系统托盘**，托盘菜单可快速打开主窗口、勾选切换 Hosts 方案与退出，双击托盘图标恢复主窗口；托盘方案直接从配置读取，无需先打开 Hosts 面板。
- 写入系统 hosts 属于修改系统文件，需要以管理员身份运行；请勿轻信来历不明的在线 hosts 规则。

> 实现参考 [RevokeMsgPatcher](https://github.com/huiyadanli/RevokeMsgPatcher)（GPLv3），特征数据来自其公开镜像；本实现做了原子写入、备份清单、进程占用检查、线程安全等加固。

## 命令行模式

无参数启动进入图形界面；以下参数进入命令行模式（扫描同步执行，结束后退出）：
```bat
WeiYa.exe --scan --json --out result.json     :: 扫描默认安全细分类，JSON 输出并写文件
WeiYa.exe --scan --deep --drive C:            :: 深度扫描（含大文件 / 重复文件 / 闲置），限 C 盘
WeiYa.exe --scan --clean --yes                :: 扫描并静默清理命中项（文件先移入回收站）
WeiYa.exe --scan --subs "临时文件,Chrome 缓存" --json   :: 指定细分类（显示名）
```

- `--clean` 必须配合 `--yes`；命令行清理复用与界面一致的安全兜底（系统关键目录保护、个人资料红线、回收站优先）。
- 输出同时写入 `--out` 指定文件；GUI 子系统程序无控制台，脚本场景请使用 `--out` 或重定向。

## 清理历史

每次清理自动记录时间、条目数、成功 / 失败与释放空间（按细分类统计），存于用户目录 `AppData/Roaming/WeiYa/clean-history.json`（最多 200 条）。清理页「清理记录」按钮可查看汇总、导出 CSV 或清空。

## 个人资料（受保护数据）

「个人资料」标签页集中展示以下与用户强相关的数据，**永不进入自动清理流程**：

| 分类 | 内容 | 来源 |
|---|---|---|
| 浏览器书签 | 各浏览器 Profile 的 `Bookmarks` 文件 | Chrome / Edge |
| 保存密码 | `Login Data` 密码库 | Chrome / Edge |
| Cookie | `Cookies` 数据库 | Chrome / Edge |
| 聊天记录 | 微信（旧版 / 4.0）、QQ 账号消息库目录 | WeChat Files / xwechat_files / Tencent Files |
| 工作文档 | 文档、下载目录下的常见办公文档（按最近修改时间取前 N 条） | Documents / Downloads |

面板提供的操作均为**用户主动发起**：

- **查看**：表格列出类型、名称、路径、大小与最近修改时间。
- **定位**：在资源管理器中选中对应文件 / 目录。
- **打开**：打开所在目录。
- **复制路径**：复制选中条目的绝对路径到剪贴板。
- **删除所选**：二次确认后逐条删除，不可恢复；面板不提供一键清理，默认不勾选。
- **导出清单**：将当前清单导出为 CSV（含类型、名称、路径、大小、修改时间）。

> 红线：书签、密码库、Cookie、聊天记录、工作文档永远不在自动清理范围；清理器对该类条目直接拒绝删除。

## 文件检索

「文件检索」标签页在本地维护一份**内存文件名索引**，只保存路径、名称、扩展名、大小、修改时间、盘符等元数据，**不读取文件内容、不缓存文件头**，以此把内存占用压到最低。

- **建索引**：切到本页时若索引为空，后台线程遍历可扫描磁盘重建一次；遍历剪枝系统 / 程序 / 受保护目录，跳过符号链接与重解析点避免环与重复计入。重建完成后搜索全部在内存完成，不再二次遍历磁盘。
- **匹配**：关键词为空返回全部；含 `*` / `?` 时按通配（大小写不敏感）匹配，否则按文件名子串包含。
- **过滤与排序**：可按盘符（全部 / 各盘符）、类型（文件 / 目录）、大小区间（最小 / 最大 MB）、修改时间区间（近 7/30/90/180/365 天）、扩展名白名单过滤，按名称 / 大小 / 修改时间排序。
- **结果操作**：双击或「打开所在目录」定位到资源管理器，「复制路径」把绝对路径写入剪贴板；状态栏显示命中条数与索引估算占用。
- **结果限量**：未输入关键词时不加载结果，仅提示输入；搜索结果默认截断前 500 条，命中更多时提示细化关键词，避免一次性渲染海量行。
- **目录剪枝**：建索引时跳过 `node_modules`、`site-packages`、`venv`/`.venv`、`__pycache__`、`.git`、`.gradle` 等依赖与缓存目录，降低索引体积与噪音。
- **高性能预留**：当前以目录遍历建索引；`IndexSource` 已预留 NTFS MFT 直读、USN 日志增量两种来源，后续可在不改动检索接口的前提下替换为更轻量的卷内索引。

## 目录结构

```
WeiYa/
├── CMakeLists.txt
├── LICENSE
├── README.md
├── CHANGELOG.md
├── CONTRIBUTING.md
├── .github/
│   └── workflows/
│       └── build-windows.yml       # GitHub Actions：云端 Windows 打包绿色版
├── config/
│   └── junk-rules.json            # 外置清理规则（可追加扫描目标）
├── docs/
│   └── screenshots/               # 界面截图占位
├── scripts/
│   ├── build.bat                   # 一键构建（自动检测编译器 + 打包绿色版）
│   ├── build_windows_vs.bat        # VS2022 + Qt6 构建
│   └── build_windows_mingw.bat     # MinGW + Qt6 构建
└── src/
    ├── common/                      # 公共工具与数据结构
    │   ├── resultitem.h/.cpp        # 结果条目、分类、建议级别
    │   ├── filesystemutil.h/.cpp     # 路径枚举、大小统计、删除
    │   ├── filehash.h/.cpp          # SHA-256 分块哈希
    │   ├── junkrules.h/.cpp         # Windows 垃圾/浏览器/开发缓存内置规则
    │   ├── ruleconfig.h/.cpp        # 外置 junk-rules.json 解析与环境变量展开
    │   ├── systeminfo.h/.cpp        # 系统版本、制造商/型号与厂商系识别
    │   └── processadvice.h/.cpp      # 进程必要性启发式判定（含厂商配套保护）
    ├── scanner/                     # 扫描器（实现 BaseScanner 接口）
    │   ├── emptyfolderscanner.*
    │   ├── junkfilescanner.*
    │   ├── largefilescanner.*
    │   ├── duplicatefilescanner.*
    │   ├── idlefilescanner.*        # 闲置文件按时间分代
    │   ├── installedappscanner.*    # 已安装软件线索（Windows）
    │   ├── processscanner.*         # 运行进程枚举（Windows）
    │   ├── startupscanner.*           # 注册表 Run + 启动文件夹（Windows）
    │   ├── shortcutscanner.*         # 失效快捷方式扫描（Windows）
    │   ├── chatcachescanner.*        # 聊天软件可再生缓存（Windows）
    │   ├── regorphanscanner.*        # 注册表孤儿卸载项线索（Windows）
    │   ├── privacytracescanner.*    # 最近文档/访问痕迹（Windows）
    │   └── protecteddatascanner.*    # 个人资料：书签/密码/Cookie/聊天/文档（Windows）
    ├── indexer/                      # 内存文件名索引（检索）
    │   ├── indexquery.h              # 检索条件：盘符/类型/大小/时间/扩展名/排序
    │   ├── fileindex.h/.cpp          # 索引重建、过滤、关键词匹配、排序与内存估算
    ├── cleaner/cleaner.*            # 执行删除与安全兜底
    ├── cleaner/uninstaller.*        # 官方卸载调用与卸载残留（注册表/目录/快捷方式/启动项）清理
    ├── treasure/antirevoke.*        # 百宝箱引擎：补丁目录解析、特征匹配、原子写入、备份还原
    └── ui/
        ├── main.cpp
        ├── apptheme.*               # 主题样式生成（主题色 / 背景 / 全局 QSS / 字体）
        ├── theme.*                  # 外观配置模型与预设、QSettings 持久化
        ├── mainwindow.*             # 主窗口（左侧导航 + 各页 + 细分类勾选 + 维度/磁盘切换）
        ├── resultmodel.*            # 表格模型，含大类/子类/磁盘聚合
        ├── profilepanel.*           # 个人资料面板（查看/定位/打开/复制/删除/导出）
        ├── searchpanel.*            # 文件检索页（内存索引搜索、多维过滤、排序、定位）
        ├── apppanel.*               # 软件管理页（已装软件注册表清单与位置线索）
        ├── appearancepanel.*        # 外观设置页（主题色 / 背景切换）
        ├── animatedprogressbar.*     # 平滑过渡动画进度条
        ├── piechartwidget.*         # 环形占用分布图（自绘，0 字节单独标注）
        └── resources/               # qrc 图标资源
            └── icons/check.svg      # 复选框白色对勾
```

## 环境依赖

- C++17 编译器：MSVC 2022 或 MinGW-w64
- Qt 6（Widgets、Concurrent 模块）
- CMake 3.16+

## 在 Windows 上编译

### 一键构建（推荐）

安装好编译器、Qt6 与 CMake 后，在仓库根目录运行：

```bat
scripts\build.bat            REM 自动检测 VS / MinGW，编译 Release 并打包
scripts\build.bat vs         REM 强制使用 Visual Studio 2022
scripts\build.bat mingw      REM 强制使用 MinGW-w64
```

脚本会完成 CMake 配置、Release 编译，并通过 `windeployqt` 把 Qt 运行库打包到 `dist\WeiYa\`（绿色版）。若 Qt6 未在 PATH，可设置环境变量 `CMAKE_PREFIX_PATH` 指向 Qt6 安装目录。

### 方式一：Visual Studio 2022

1. 安装 VS2022，勾选「使用 C++ 的桌面开发」；
2. 安装 Qt6，选择 MSVC 对应的组件；
3. 双击运行 `scripts\build_windows_vs.bat`，或在 Qt Creator 中打开 `CMakeLists.txt` 直接构建。

产物：`build\Release\WeiYa.exe`

### 方式二：MinGW

1. 安装 MinGW-w64 并加入 PATH；
2. 安装 Qt6 MinGW 版本；
3. 运行 `scripts\build_windows_mingw.bat`。

### 手动打包成绿色版

在构建目录执行 Qt 自带的依赖打包工具，把 Qt 运行库复制到 exe 同目录：

```bat
windeployqt --release build\Release\WeiYa.exe
```

### CI 自动打包（无需本机环境）

Windows 绿色版也可由云端 CI 直接构建，本机不用安装 Qt 或编译器：

- 工作流：`.github/workflows/build-windows.yml`，运行在 GitHub 托管的 **Windows** runner（`windows-latest`），自动安装 Qt6（MSVC 2022 x64）、CMake 编译 Release，并经 `windeployqt` 打包。
- 触发方式：推送到 `main`、推送 `v*` 标签，或在 Actions 页面手动 `Run workflow`。
- 产物：`WeiYa-windows-x64` 绿色版压缩包（含 `WeiYa.exe` 与 `config/junk-rules.json`），在流水线的 **Artifacts** 中下载。
- 说明：GitCode 自带共享 runner 为 Linux 容器，无法产出 Windows 可执行文件；GitCode 仓库作为代码镜像，Windows 安装包统一由 GitHub Actions 构建。

## 安全设计

- 清理前弹窗确认，显示勾选项数量与预计释放空间；文件类条目优先移入回收站（可从回收站恢复），失败才退回永久删除；「回收站」细分类本身是回收站内容，直接删除。
- 注册表孤儿项删除前自动导出 `.reg` 备份（`AppData/Roaming/WeiYa/reg-backup/<时间戳>/`），备份失败则不删除。
- 兜底保护：拒绝删除盘根目录、`Windows`、`Program Files`、用户主目录、`ProgramData` 等系统关键位置（均按本机实际路径解析，不假设系统盘符）；其中明确可再生的系统缓存（Windows\Temp、SoftwareDistribution\Download、Prefetch 等）与用户目录下的开发缓存单独列入清理白名单。
- 浏览器缓存只清可再生目录，书签（Bookmarks）、密码库（Login Data）、Cookies、扩展设置均不在清理范围。
- 聊天缓存只收集账号目录下的缓存子目录，不触碰消息库（Msg）；站点数据不含 Cookies、密码与书签。
- 厂商自家配套进程（驱动 / 控温 / 键鼠 / 控制中心）不自动结束，需人工判断。
- 个人资料（书签 / 密码库 / Cookie / 聊天记录 / 工作文档）在清理器层直接拒绝删除，只能在「个人资料」面板由用户手动处理。
- 大文件 / 重复文件需人工勾选，工具不会自动删除。

## 可调参数

扫描阈值已外置到 `config/junk-rules.json` 的 `thresholds` 节（`largeFileMinMB`、`largeFileTopN`、`duplicateMinMB`、`idleActiveDays`、`idleLowDays`、`idleOldDays`、`idleMinMB`、`idleTopN`、`installedAppTopN`），免编译调整，非法值与缺项回退程序默认。

- 新增垃圾路径：优先在 `config/junk-rules.json` 的 `targets` 追加（免编译）；内置兜底规则在 `src/common/junkrules.cpp` 的 `systemJunkTargets()` / `browserCacheTargets()` / `devCacheTargets()`。
- 进程判定白名单与关键词表集中在 `src/common/processadvice.cpp`，可按本机情况调整。

## 路线图

- [x] P1：聊天软件可再生缓存、浏览器站点数据细分、注册表孤儿卸载项线索、隐私痕迹扫描。
- [x] 系统版本与整机品牌机型识别，厂商自家配套进程标记为谨慎、避免误杀。
- [x] 解析注册表 Uninstall 项，补充已安装软件的权威清单、版本 / 发布者 / 安装位置与缓存目录线索。
- [x] 软件卸载与残留清理：调用官方卸载向导，回收注册表卸载项、缓存 / 配置目录、开始菜单快捷方式与开机启动项。
- [x] 进程页支持独立刷新，扫描过程在进度条上分步反馈。
- [ ] 厂商预装软件 / 服务专项规则：按识别出的厂商系整理预装缓存与可禁用代理。
- [x] 注册表孤儿项支持一键清理（删除前自动备份注册表项为 .reg）。
- [x] 纳入计划任务、系统服务的自启识别（Run/RunOnce、启动文件夹、计划任务、自动启动服务，含 StartupApproved 状态标注）。
- [x] 回收站清理改为 `SHFileOperation`「移入回收站」，保留一次撤销机会（除「回收站」细分类本身外，清理统一走回收站）。
- [ ] 接入 Win32 进程创建通知，替代当前 4 秒定时轮询。
- [x] 扫描规则外置到 `config/junk-rules.json`，免改代码追加扫描目标；扫描阈值仍在代码参数中。
- [x] 扫描阈值（大文件/闲置分代等）也迁移到配置文件。
- [ ] 文件检索接入 NTFS MFT 直读 / USN 日志增量，替换目录遍历建索引。
- [x] 检索页大小区间 / 修改时间 / 扩展名的界面数值过滤控件已落地。
- [ ] 重复文件相似图片检测（感知哈希）与冷热度综合评分（结合 Jump List 使用痕迹）。
- [x] 目录级占用分析（目录快照对比 + treemap / sunburst 聚合钻取视图）。

## 已知限制

- 文件系统通常只保存时间戳、不保存访问次数；「很少使用 / 久未使用」以最后访问时间（退回修改时间）推断。Windows 可关闭最后访问时间更新，此时分类会基于修改时间。
- 软件活跃度没有可靠的本地启动次数来源，当前枚举安装目录 / 用户目录下的程序目录作为线索，目录修改时间仅作参考。
- 进程「是否必要」为启发式判定（系统关键 / 安全软件白名单 + agent/更新代理关键词 + 文件公司名），不是权威结论；白名单与关键词表集中在 `processadvice.cpp`，可按本机情况调整。
- 结束进程需要对应权限，系统服务、受保护进程可能结束失败；部分操作建议以管理员身份运行。
- 启动项已覆盖注册表 Run/RunOnce、启动文件夹、计划任务与自动启动服务；实时防护为定时轮询（4 秒），不是内核级进程创建通知。
- 命令行模式为 GUI 子系统程序，输出请配合 `--out` 或重定向使用。
- 全盘扫描大文件 / 重复文件 / 闲置文件耗时与磁盘容量、文件数量相关，界面在后台线程扫描，不阻塞 UI。
- 早期版本曾在 Linux + Qt6 环境编译通过；后续 P1 改动尚未在 Qt6 环境完成完整编译复核，首次 Windows 包由 CI 工作流构建时统一验证编译结果。

## 贡献

欢迎 Issue 与 Pull Request，提交规范见 [CONTRIBUTING.md](CONTRIBUTING.md)。

## 许可

本项目基于 [MIT License](LICENSE) 开源。
