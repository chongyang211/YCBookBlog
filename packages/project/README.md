# 百宝箱（ToolBox）

覆盖 macOS / Windows / Linux / Web / Android / iOS 六端的分类别工具集应用。
设计文档：plan/00.百宝箱技术设计方案.md（v2，单一事实来源）。

## 当前状态

- **M0 骨架已完成**：C ABI 契约（`core/include/box/box.h`）、模块注册表、
  manifest（11 个分类）、内置极简 JSON、GoogleTest 单测、冒烟程序
- **M1 垂直切片已完成**：wasm 桥（`frontend/packages/box-bridge`）+ Vue3 壳
  （`frontend/apps/web`，Vite 热更新调试），浏览器可见可点
- **M2 工具框架铺量已完成**：通用渲染器四种（文本/多行、数字滑条、下拉选择、开关，
  另加 number 输入）+ P0 工具六件（编码转换 / 文本哈希 / 进制转换 / 单位换算 /
  字数统计 / 密码生成器）；新增工具只写核心侧，前端零改动
- **开发工具 P0 批已完成**（plan/01 已批准实施）：nlohmann/json（v3.12.0，单头
  文件）/qrcodegen/tiny-AES 三库
  vendor 进 `core/third_party/`（登记见 `core/third_party/NOTICE.md`）；
  新增 devtools.json（格式化/压缩/校验/转义/统计，数字保真 + 键排序，
  替代原 devtools.json.pretty）、devtools.json.diff、devtools.uuid（v4/v7）、
  devtools.timestamp、devtools.qrcode、security.aes（分类转 live）；hash 增
  SHA-512/HMAC-SHA256/CRC32，codec 增 base32/base58；桥接层每次 invoke 注入
  32 字节熵（`_box_entropy`），passgen 与 AES 盐/IV 复用；qrcode 结果由前端 canvas
  点阵渲染；单测 67/67
- **开发工具 P1 批（自包含子集）已完成**：devtools.json.codegen（JSON→TS/Java/C#/
  Go/Python 类型推断生成）、devtools.jwt（base64url 解码 + HS256 验签，exp/iat/nbf
  可读化；RS 系验签按方案约定不做）、devtools.regex（std::regex，匹配/分组/替换，
  旗标 i/m/g）、devtools.cron（5 字段解析 + 下次 N 次执行时间，UTC 口径，
  dom/dow 并集语义，7=周日）；单测 77/77
- **plan/01 v2 方案已评审通过（2026-12-17，待拆 spec 实施）**：五大工具族
  （JSON 实验室 / 编码与加解密 / 二维码工作室 / 网络工具 / 接口调试 `api` 分类）
  + 商业化 UI（`box-ui` 设计系统、CodeMirror 6 工作台）+ 宿主能力桥 HostBridge
  （C ABI 不变；桌面壳单命令 `box_host_call`）+ manifest v2 扩展入口；分期
  V2-A..G 与 spec DEV-6..12 见 `plan/01`，`plan/00` 已同步回写（v2.1）
- **DEV-6 已实施（2026-12-17，spec `implemented`）**：
  `specs/DEV-6.设计系统与工作台框架.md`（V2-A：`frontend/packages/box-ui/`
  令牌/约 30 组件/CodeMirror 6 封装、渲染器/工作台注册表、⌘K 命令面板、
  主题三态、能力徽标、manifest v2 前端适配；web 三页重写，单测 39/39，
  入口 168KB ≤ 300KB 门禁）
- **DEV-7 已实施（2026-12-17，spec `approved`，未 commit）**：
  `specs/DEV-7.JSON实验室.md`（V2-B：json-lab 工作台 11 操作、核心新模块
  `devtools.json.path`/`devtools.json.convert`、vendor yaml-cpp/toml++/pugixml
  入库、树视图复制路径、宿主 Ajv Schema 校验、>2MB worker、示例/历史；
  核心单测 107/107，前端 50/50，入口 184KB ≤ 300KB，wasm 662KB→1.0MB ≤ 2MB）
- **DEV-8 已实施（2026-12-17，spec `implemented`，未 commit）**：
  `specs/DEV-8.编码与加解密套件.md`（V2-B：codec 扩展 base64url/base85/
  html_entity/unicode/ascii/rot13；hash 模块面补 HMAC（key 触发）/CRC32/
  SHA-224/384 + format/uppercase；AES 增 GCM（自写 GHASH，NIST + OpenSSL/
  python cryptography 向量对拍）/ECB（红字）/AES-192/padding/aad/combined；
  新模块 `security.kdf`（PBKDF2 参数化）与 `security.key.info`（新增
  `support/asn1`：PEM/DER/X.509/PKCS 解析 + SHA-256 指纹）；codec-lab
  流水线工作台（上限 10 步、>2MB 转 worker）与 security-lab 五区工作台
  （对称/KDF/非对称 WebCrypto/证书/JWT RS·ES 宿主验签）；公共 worker
  `box.worker.ts`。核心 ctest 136/136，前端 67/67，入口 209KB ≤ 300KB，
  wasm 1.1MB ≤ 2MB）
- **DEV-9 已实施（2026-12-17，spec `implemented`，未 commit）**：
  `specs/DEV-9.二维码工作室.md`（V2-D：`devtools.qrcode` 增 op=gen/template/
  parse——九类内容模板（text/url/WiFi/vCard/MeCard/SMS/mailto/tel/geo，
  WiFi/MeCARD 转义 + mailto percent 编码）、识别结果结构化解析、version
  1–40 指定；qr-studio 工作台五区（生成/模板/批量/识别/历史）；样式渲染
  （前景背景色/圆点/圆角/定位点三形态/Logo 内存不落盘）；PNG/SVG/剪贴板
  导出；识别走宿主 BarcodeDetector + jsQR 懒加载（127.7KB chunk 不占
  wasm）+ 摄像头 getUserMedia；`qr.decode` 能力探针；历史 ≤20 条。
  核心 ctest 151/151，前端 84/84，入口 234.7KB ≤ 300KB，wasm 1.1MB ≤ 2MB）
- **DEV-10-A 已实施（2026-12-17，spec `implemented`，未 commit）**：
  `specs/DEV-10.网络工具与宿主能力桥.md`（V2-E A 批）：核心 `network.ip`
  （op=info/cidr/convert，IPv4/IPv6 解析与类型表、CIDR 网络/广播/掩码/范围/
  主机数、IP↔int/hex）与 `network.url`（scheme/userinfo/host:port/path/
  query 键值解码/hash 拆解，无 scheme 补 https）；`network` 分类转 live。
  box-bridge `host-bridge.ts`（HostCallError 七码 + createWebHostBridge：
  net.http.request 支持 cors/probe 双模式与 10MB 上限、net.dns.resolve
  DoH 三家并发对比 + 自定义端点、net.rdap.lookup rdap.org 引导）+
  `registerHostModules`；apps/web 四宿主模块（network.dns/rdap/
  http.inspect/domain）+ DnsLab/DomainLab 工作台 + ToolView 按 impl 分派
  （core=wasm 同步 / host=HostBridge 异步）+ net.* 运行时探针（离线
  unavailable）+ 请求历史 ≤50 条脱敏 + 合规提示常驻。核心 ctest 164/164，
  前端 120/120，入口 251.8KB ≤ 300KB，wasm 1.2MB ≤ 2MB。
  B 批的 Tauri 宿主桥 `box_host_call`（file.save）已随 v2.6.0
  `packages/design/v2.6.0/plan-0-project-desktop-host-bridge.md` 实施；
  其余（network.tls/ports、WHOIS、安全头完整检查）另行立项。
- **DEV-11-A 已实施（2026-12-17，spec `implemented`，未 commit）**：
  `specs/DEV-11.接口调试客户端.md`（V2-F A 批）：核心 `devtools.curl`
  （op=parse：curl 常用旗标子集 + 引号切分 + 多 -d 拼接 + auth 识别 +
  未知旗标中文报错；op=gen：curl/fetch/python 三语言片段）+ `api` 分类
  live；box-bridge `net.http.request` 增 body（GET/HEAD 带体 → INVALID）；
  apps/web 宿主模块 `api.request` + ApiClient 三区工作台（集合/历史/环境
  侧栏 │ 请求构建 Query/Headers/Auth/Body │ 响应区复用 http-response
  口径）+ curl 导入回填 + 三语言代码片段 + 导出导入 + 环境变量工作台层
  插值 + 历史 ≤50 条脱敏 + GET/HEAD 禁 body + api 分类合规提示常驻。
  核心 ctest 178/178，前端 136/136，入口 273.5KB ≤ 300KB，wasm 1.2MB。
  B 批（Capacitor HTTP、multipart、OAuth2、Postman/OpenAPI 导入）待桌面
  壳就绪另行立项；真机浏览器冒烟留手测。
- **DEV-12-A 已实施（2026-12-18，spec `implemented`，未 commit）**：
  `specs/DEV-12.商业化打磨与测试.md`（V2-G A 批）：设置页 `/settings`
  （外观/数据/关于三分区）+ `settings/data-keys.ts` 统一登记 7 个 `tb.*`
  key（整包导出 version 1 / 按 key 整体覆盖导入 / 二次确认清除 / 含令牌
  导出警告）；a11y：box-ui Input/Textarea/Select ariaLabel 直达内部控件 +
  Button aria-busy + JsonViewer/RawViewer region 语义 + 12 处原生控件补
  label + 对比度审计（muted 调深为 #5E6A7E、新增 --success/warning/
  danger-text 深色变体、21 处文字前景替换，复跑 ALL PASS）；性能：JsonViewer
  高亮 512KB 阈值降级 + JsonTree 预构建 20000 上限；快捷键：useHotkeys
  注册/注销配对修复 + `?` 帮助面板；响应式：底部 Tab「搜索」修为打开命令
  面板。vitest 159/159，入口 282.9KB ≤ 300KB。B 批（Playwright e2e、
  桌面兼容矩阵）待桌面壳就绪另行立项；浏览器侧手测清单见 spec §6.2。
- **DEV-14 音频工坊 P0 已实施（2026-12-18，spec `specs/DEV-14.音频工坊P0.md`
  approved→实施，未 commit）**：按现实调整口径（spec §8.1 拍板）：主线程
  Web Audio `decodeAudioData` 解码单轨 + WAV（TS 直写 16/24-bit）/MP3
  （@breezystack/lamejs 懒加载，LGPL-3.0 已登记 NOTICE）输出；5 操作
  （convert/trim/merge/volume/extract）引擎在
  `apps/web/src/workspaces/audio-studio/engine/`（pcm 纯函数/wav-writer/
  mp3-lame/decode/operations，线性插值重采样+峰值标准化两遍法）；音频工坊
  `AudioStudio.vue`（波形 WaveformCanvas 选区拖拽/TransportBar 循环试听/
  示例音频脚本合成/批量队列/zip 复用 export-zip）；宿主模块
  `media.audio.*` 五条（ui.workspace=audio-studio）+ `media.audio` 探针 +
  `tb.audiostudio.history` ≤20 条登记 data-keys。vitest 194/194（+24）、
  入口 286.2KB ≤300KB、lamejs chunk 165KB 懒加载。mediabunny/M4A 无损
  直通/Worker 化随 DEV-15 视频工坊补；浏览器侧全流程手测留用户。
- **DEV-15 工具收敛与新增已实施（2026-12-18，spec
  `specs/DEV-15.工具收敛与新增.md`，未 commit）**：收敛批六个重复模块
  `ui_json` 增 `{"hidden":true}`，前端三处过滤，devtools 卡片 16→11、
  security 3→1。P0 四项：`text.case`、`text.diff`（LCS 复用
  DiffRenderer）、`calc.color`（WCAG）、`devtools.timestamp` 增 `text`
  反向解析。P1 四项：`text.clean`（正则删行/去重/排序管线）、
  `network.status`（RFC 9110/9111 55 条中文速查）、`calc.datecalc`
  （diff/add/workdays 纯算历法）、`devtools.lorem`（键名启发式中文假
  数据，seed 可复现）；第 7 项 `media.image2base64` 取消（与 DEV-13
  `media.image.base64` 重复）。核心 ctest 227/227、wasm 1.4MB ≤2MB、
  build 门禁全绿、wasm node 冒烟 11/11。前端零改动。
- **DEV-16 视频工坊 P0 已实施（2026-12-18，spec
  `specs/DEV-16.视频工坊P0.md`，未 commit；编号按 specs/ 空缺重编，plan/04
  §10 原 DEV-15/16/17/18 顺延）**：mediabunny 1.66.8（MPL-2.0，懒加载
  800.8KB 独立 chunk + NOTICE 登记）承载视频管线；六操作（转换/裁剪
  极速·精确/合并 无损·统一重编码/压缩 质量·码率·目标大小/截帧/去音轨）
  + `video-studio` 六 tab 工作台（`<video>` + 胶片条 + 波形选区）+
  重编码类 op 进 Worker（纯转封装/截帧主线程）；提取音频升级 mediabunny
  主路径（AAC→M4A 无损直通 + OGG·AAC 编码，DEV-14 延后项闭环）。
  vitest 231/231（+37）、ctest 227/227、build 门禁全绿（入口静态依赖无）。
  真机冒烟留用户。
- **DEV-17 图片与音频工坊 P1 已实施（2026-12-18，spec
  `specs/DEV-17.图片与音频工坊P1.md`，未 commit；plan/04 §10 原 DEV-16
  重编）**：图片 P1 七项（滤镜九种单次像素遍历 / 文字·Logo 水印九宫格平铺 /
  favicon 多尺寸 PNG + PNG-in-ICO 自写封装 / 拼图长图 / 九宫格切图 /
  直方图量化主色 + 放大镜取色 / SVG blob-URL 安全栅格）+ 音频 P1 五项
  （变速变调重采样 0.25–4× / 混音 ≤4 软膝 tanh 限幅 / 静音滑窗检测·删除·
  切分 / ID3v2.3·2.4 仅读解析 / 铃声 30s·40s 模板，M4A 走 mediabunny
  AudioSampleSource）。manifest 媒体条目 11→23；ImageStudio 增
  滤镜/水印/图标/更多四 tab，AudioStudio 增 变速/混音/静音切分/更多四 tab
  （P1 tab 均独立子组件懒加载，「更多」内收纳，Q1 口径）。零新 npm 依赖。
  vitest 275/275（+44）、ctest 227/227、build 门禁全绿（入口 289.5KB
  ≤300KB）。真机冒烟（ICO favicon/SVG 恶意样本/铃声 M4A）留用户。
- **DEV-18 视频工坊 P1 已实施（2026-12-18，spec
  `specs/DEV-18.视频工坊P1.md`，未 commit；plan/04 §10 原 DEV-17 重编）**：
  帧变换管线（裁剪/旋转/翻转/缩放/横转竖三模式，逐帧重编码 + 音频逐包拷贝）
  + GIF（gifenc 1.0.3 MIT 懒加载分包，全局调色板，宽 ≤800/fps 5–25/
  体积预估与 >20MB 警告）+ 变速（0.25–4× 变速变调，视频时间戳缩放 +
  StreamingResampler 流式音频重采样）+ 水印（复用 DEV-17 水印内核逐帧
  drawImage，预览同内核）+ 雪碧图（≤100 帧/单边 ≤8192/mm:ss 叠加/逐帧
  zip）+ 分段切割（等分/段长，默认关键帧重封装 actualStart 提示，≤20 段
  失败隔离）。VideoStudio 增 画面/GIF/变速/水印/更多 五 tab（P1 子组件
  懒加载）；manifest 媒体条目 23→30。vitest 299/299（+24）、ctest 227/227、
  build 门禁全绿（入口 290.5KB ≤300KB）。GIF 播放/变速音画同步等真机
  冒烟留用户；回退引擎按拍板不集成（单独立项评审）。
- **DEV-19 媒体工坊信息架构与架构重构已实施（2026-12-18，spec
  `specs/DEV-19.媒体工坊信息架构与架构重构.md`，未 commit；原「媒体 P2 与
  商业化打磨」顺延为 DEV-20）**：media 分类页收敛为「图片工坊 / 音频工坊 /
  视频工坊」三张入口卡，工具条目隐藏但命令面板可搜并经 `/t/<id>` 直达落地
  （`media.video.mute` 补隐藏条目）；新增 `apps/web/src/media/` 三族共享层
  （工具注册表 / 统一文件上下文 / 下载·打包·格式化·历史内核 +
  StudioShell·FileSlot·ResultList）；三族 `tools.ts` 成为导航分组与 manifest
  的单一事实来源；三个工作台重写为「左侧分组导航 + 文件槽 + 工具区 +
  结果区」，18 个工具组件共用文件槽（选一次文件切换工具不丢），结果可
  下载 / 打包 / 「继续处理」；视频「画面」拆为裁剪旋转与分辨率两工具，三处
  「更多」拆平。零新依赖。vitest 310/310（+11）、ctest 227/227、build
  门禁全绿（入口 294.4KB ≤300KB）。重编码全链路真机冒烟留用户。
- **DEV-20 媒体 P2 与商业化打磨已实施（2026-12-18，spec
  `specs/DEV-20.媒体P2与商业化打磨.md`，未 commit）**：工具参数预设（内置
  6 个 + 自定义保存/导入导出，随设置页整包导出）、图片工坊粘贴截图导入、
  设置页「媒体结果占用」与一键清空；新增图片工坊四个工具——动图拆帧
  （浏览器原生 `ImageDecoder`）/ 序列帧合成 GIF / 相似图检测 / 图片对比，
  滤镜增锐化，MP3 标签支持编辑写回。零新依赖。审计修复了 DEV-19 窄屏样式
  未生效的问题，并把窄屏导航改为紧凑换行。vitest 346/346（+36）、ctest
  227/227、build 门禁全绿（入口 297.3KB ≤300KB，距上限 2.7KB）。真实文件
  全流程手测留用户。
- **DEV-21 媒体分类体系与命名整理已实施（2026-12-20，spec
  `specs/DEV-21.媒体分类体系与命名整理.md`，未 commit；plan/05 V4-A 第一期）**：
  四槽位分类落地——`media/core/registry.ts` 引入 `MediaSlot`（basic/beautify/
  info/generate）联合类型与 `MEDIA_SLOT_ORDER` 固定组序，三族 `tools.ts` 的
  group 改槽位值并由 `*_SLOT_LABELS` 覆盖展示名（图片「画质与美化」/ 音频
  「音质与效果」/ 视频「画面与美化」），`groupTools` 按槽位序聚合（空槽位不
  出现、组内保持注册顺序）；命名去歧义——视频 trim「时长裁剪」/ crop「画面
  裁剪」、音频 merge「合并」、图片 resize「缩放裁剪」，三张工坊入口卡
  subtitle 同步；工具 id 全部不变，深链/历史/预设零迁移。零新依赖、核心零
  改动。vitest 349/349（+3）、ctest 227/227、build 门禁全绿（入口
  297.2KB ≤300KB 持平）。
- **DEV-22 媒体质量基线与黄金夹具已实施（2026-12-20，spec
  `specs/DEV-22.媒体质量基线与黄金夹具.md`，未 commit；plan/05 V4-B）**：
  共享黄金夹具库 `fixtures/media/`（14 个头部级确定性样本：PNG/JPEG/GIF 静态
  与动画/BMP 正反顶盖/WebP VP8L·VP8X/AVIF/TIFF + 截断与垃圾负向，
  `manifest.json` 记录 sha256 与期望字段，`npm run gen:fixtures` 一键重建重跑
  一致）；ctest 新增 manifest 驱动夹具回归（229/229）；vitest 新增夹具/
  WAV 黄金字节/错误码回归（355/355）；`media/core/errors.ts` 统一错误码 12 码
  三件套初稿（全路径接入留 DEV-27）；Node 纯函数基准 `npm run bench:media`
  → `quality/baseline-node.json` 入库；DEV-only 浏览器基准页 `#/dev/bench`
  （生产构建零增量）；`quality/README.md` 报告模板与阈值草案（待 DEV-25/26
  实测回填）。零新依赖。
- **DEV-23 媒体工作台 UI 重设计·布局原语与新壳已实施（2026-12-20，spec
  `specs/DEV-23.媒体工作台UI重设计·布局原语与新壳.md`，未 commit；plan/05
  Phase 1 第一步）**：七原语落地 `media/components/workbench/`（MediaWorkbench
  新壳三栏+响应式降级 / WorkbenchNav 槽位分组折叠+最近使用 / PreviewStage
  进度取消叠加 / BeforeAfterStage 滑块·并排·按住三模式对比 / ParamPanel /
  ResultStrip 原→后指标带 / QueuePanel 批量队列五态）；**双轨兼容**——
  StudioShell 增补 `#stage/#params` 槽位与新壳共享同一契约，三个工坊模板
  手术后 `<component :is>` 动态切壳（槽位内容单源零复制），40 个工具双壳
  可用（懒加载 Tab 以旧单栏卡片嵌新壳主栏，DEV-24 迁移）；开关 localStorage
  `tb.workbench` + `?wb=1/0` + 新壳顶栏切回钮；图片压缩试点接齐对比/队列/
  指标带。零新依赖、核心零改动。vitest 369/369（+14）、ctest 229/229、
  build 门禁全绿（入口 297.3KB，新壳在工作台懒加载 chunk）。真机双壳
  冒烟留用户。
- **DEV-24 媒体工作台 UI 重设计·三族迁移与收尾已实施（2026-12-20，spec
  `specs/DEV-24.媒体工作台UI重设计·三族迁移与收尾.md`，未 commit；范围
  收敛口径）**：结果带对比从压缩试点泛化到 compress/convert/resize/exif
  （标签「原图/处理后」）；图片工坊队列逐项重试接线（QueuePanel retry →
  MediaWorkbench 转发 → 单失败项重跑，成功项不动）；可访问性增量（两壳
  导航 `aria-current`、队列汇总 `aria-live`）。两项挂起待用户真机冒烟拍板：
  ①18 个懒加载 Tab 维持新壳主栏卡片形态（拆分属二阶段优化）；②
  `StudioShell` 退场（新壳未经真机验证前保留回退路径）。vitest 369/369、
  ctest 229/229、build 门禁全绿（入口 297.3KB）。
- **DEV-25 C++ 媒体功能库化与独立 wasm 模块基座已实施（2026-12-20，spec
  `specs/DEV-25.C++媒体功能库化与独立wasm模块基座.md`，未 commit）**：
  `core/src/modules/media/{common,image,audio}` 功能库分层（image_inspect
  移入 image 域，主 wasm 注册与体积 1,500,162 字节零变化）；L1 独立 wasm
  基座——`audio_l1.cpp` 指针式 C 接口（线性重采样/增益/淡入淡出，数值口径
  逐行镜像 `pcm.ts`），`build-media-wasm.sh` STANDALONE_WASM 构建 + 单域
  ≤1MB 门禁，产物 `public/wasm/l1/box_media_audio.wasm` 仅 1,538 字节；
  TS 加载器三件——session（TS 侧 bump allocator，1MB 高区、op 级 reset 无
  持久分配）、audio 类型化封装（负返回 → OUT_OF_MEMORY/PARAM_INVALID）、
  Worker 托管（每域一 Worker，terminate 取消 → CANCELLED）；对齐单测
  四种率变换/钳制/端点逐样本 diff=0。vitest 376/376（+7）、ctest 229/229。
  图片滤镜试点与运行调用面切换顺延 DEV-26。
- **DEV-26 C++ 媒体热路径扩面已实施（2026-12-21，spec
  `specs/DEV-26.C++媒体热路径扩面.md`，未 commit；范围收敛）**：
  L1 扩面两内核——image 域 `image_l1.cpp`（`_filter` 八步像素链 + `_sharpen`
  3×3 反锐化掩模，逐行镜像 `filters.ts`，10,255 字节）与 audio 域 `_peaks`
  波形分桶（镜像 `waveform.ts`，2,044 字节）；关键数值口径发现——像素出口
  为 ECMA ToUint8Clamp 半位到偶（与 `Uint8ClampedArray` 一致），滤镜中间
  clamp255 保持半位向上，两套舍入并存已注释；`l1Sharpen` 先拷 rgba 再调 C
  保住 alpha。TS 封装：session `writeU8/readU8`、`l1Peaks`、新增
  `l1/image.ts`（`l1Filter`/`l1Sharpen`）；`build-media-wasm.sh` 重构为
  `build_domain` 按域导出表。对齐单测 media-l1-image 7 例（滤镜链逐参数、
  alpha 保留、LCG 随机夹具）。vitest 383/383（+7）、ctest 229/229、
  主 wasm 1,500,162 字节零增量、入口 297.3KB。确定性缩放/量化指纹/ID3
  写回/嗅探与 inspect 扩字段/「音频信息」「视频信息」工具顺延；调用面
  切换随扩面按基准逐个做。
- **DEV-27 商业化发布门禁已实施（2026-12-21，spec
  `specs/DEV-27.商业化发布门禁.md`，未 commit）**：MediaErrorCode 全路径
  落地——`toMediaError`/`formatMediaError` 归一器（12 条关键词映射，兜底
  INTERNAL 保留原文）批量接入三族工坊 26 文件 46 处错误路径，展示统一
  「文案+建议」；Playwright(Chromium) 最小 e2e（`@playwright/test`
  devDependency + 系统 Chrome `channel:'chrome'` 免下载浏览器二进制，
  `npm run e2e` 4 条冒烟：首页/新壳进入/图片压缩夹具出结果/许可可见）；
  留档三件——`quality/kernel-matrix.md`（内核兼容矩阵+降级替代说明+
  Safari/Firefox/WebView 待实测清单）、`quality/a11y-audit.md`（达标 7 项
  +修复 2 项：MediaWorkbench landmark、FileSlot 键盘触发）、
  `quality/release-checklist.md`（6 节发布清单+首次签核）；设置页「关于」
  补开源许可呈现（NOTICE 为单一事实来源）；quality/README 阈值定稿（L1
  对齐类实测定稿、浏览器侧输出质量留草案）。vitest 403/403、ctest
  229/229、e2e 4/4、入口 297.8KB、主 wasm 1,500,162 字节零增量。
  Safari/Firefox/WebView 真机实测待设备配合（矩阵标待实测）。
- **DEV-28 媒体信息与嗅探补全已实施（2026-12-21，spec
  `specs/DEV-28.媒体信息与嗅探补全.md`，未 commit；DEV-26 顺延项核实后
  的补全批）**：`media/core/sniff.ts` 统一格式嗅探（magic bytes 15+ 格式，
  内容优先扩展名兜底）；「音频信息」（`media.audio.info`：容器/编解码/
  时长/采样率/声道/码率估算/ID3 概要，mediabunny 元数据级读取不解码）与
  「视频信息」（`media.video.info`：复用 probeVideoFile）两内联工具落地，
  plan/05 Q7 槽位 ③ 补足；**DEV-26 §5.3 失实顺延项除名回流**（ID3 写回
  `writeId3Tag` 与感知指纹 dHash 经 grep 实证已存在）；确定性缩放与 L1
  调用面切换按 DEV-22 基准暂缓（TS 热路径 2–6ms，切换收益小，触发条件
  已登记）；AudioStudio/ImageStudio 根组件 3 处裸 catch 归一补漏；
  `trackValue` 裸调用丢 `this`（mediabunny `_backing` 报错）根因修复。
  vitest 421/421、ctest 229/229、e2e 5/5（+音频信息 WAV 冒烟）、入口
  298.1KB、主 wasm 零增量。**plan/05 全部环节闭环**（含 2026-12-21 的
  §附 跨文档回写：plan/04 §3.1/§8.3/§11.4 与 plan/00 §4.4 已同步 v2 口径）。
- **DEV-29 可访问性自动化与文档实况对齐已实施（2026-12-21，spec
  `specs/DEV-29.可访问性自动化与文档实况对齐.md`，未 commit）**：
  axe-core 自动扫描接入 e2e（`e2e/a11y.spec.ts` 首页/设置页/媒体工作台
  三页 critical=0 断言；`@axe-core/playwright` devDependency + NOTICE
  登记）；FileSlot `aria-live="polite"` 播报落地（添加/拒绝结果）；
  axe 扫描发现并修复 `label-content-name-mismatch`（serious，`.drop`
  改内容自然命名）；README「P1 剩余」过时项实况对齐（格式互转随 DEV-7
  五格式互转落地、二维码识别随 DEV-9 BarcodeDetector+jsQR 落地、Tauri
  壳工程与 `box_host_call` v2.1 起就位）。vitest 421/421、ctest 229/229、
  e2e 8/8（smoke 5 + a11y 3）、入口 298.1KB、主 wasm 零增量。
- **DEV-30 常见加解密算法补全已实施（2026-12-22，spec
  `specs/DEV-30.常见加解密算法补全.md`，未 commit；`plan/06` v3）**：核心自研
  DES / 3DES / RC4 / SM4 / SM3（标准向量 + 与 CryptoJS / OpenSSL / Node
  `crypto` 对拍），新模块 `security.legacy`、`security.sm`（口令信封与
  CryptoJS / openssl 互通），`devtools.hash` 增 `sm3`；安全工作台对称区算法
  下拉 AES / DES / 3DES / RC4 / SM4，淘汰算法标注「不安全，仅用于兼容历史
  数据」。ctest 256/256（+27）、vitest 421/421、e2e 14/14（+6：安全工作台
  DES / 3DES / RC4 解密冒烟、SM4 raw 加密、哈希工具 SM3 选项、安全工作台
  axe 扫描）、入口 280.8KB
  （`SecurityLab` 改为懒加载后，低于此前基线 298.1KB）、主 wasm 1,539,449
  字节（+39,287，≤2MB）。
- **基础库收敛：接入 yc_common + 8.1 缺陷修复已实施（2026-12-29，设计文档
  `work/1.创意点子/13.跨平台基础库与播放器改造方案.md` §6.5 / §8.1，未 commit）**：
  ① `core/CMakeLists.txt` 去掉 `BOX_USE_COMMON`，改为常开依赖 `packages/common_abi`
  的 `yc_common_static`（`find_package(YcCommon)` 优先，否则源码树子目录；关闭 media）；
  `scripts/build-wasm.sh` 先跑 common_abi 的 `build_wasm.sh`（产物在
  `build/yc-wasm-dist/`）再把 `libyc_common_static.a` 与头文件链进主 wasm。
  ② 去重：`support/hash.cpp` 的 CRC32 / MD5 / SHA-1 / SHA-256 与十六进制输出改调
  `yc_hash` / `yc_codec`（SM3、SHA-224/384/512、HMAC 仍在 core）；各模块里 14 处手写的
  base64 / hex 编解码收敛到 `support/codec.hpp`（保留旧宽松语义：
  `standard_only` / `strict_length` 两个兼容开关），替换前后由
  `tests/codec_compat_test.cpp` 的 7 组输出快照锁定。
  ③ 缺陷修复（各配回归测试）：`box_invoke` 外层 catch-all；`std::stoi/stod` 全部改为
  `support/numparse.hpp` 的非抛异常解析（ip / url / keyinfo / cron / color / timestamp）；
  `keyinfo` 的 `timegm` 改为 `support/datetime.hpp` 纯算术换算（Windows 可用）；cron
  步长溢出死循环；JSON 输出 NaN / inf 改为 `null`；音频 convert 重采样后按目标采样率
  写 WAV 头；L1 client 请求结束后摘掉 abort 监听；设置页导入 / 清除后计数即时刷新；
  L1 wasm 经 `BASE_URL` 加载。
  ④ 验证：ctest 272/272（+16）、vitest 426/426（+5）、`vue-tsc` + `vite build` 零错误、
  e2e 14/14（系统 Chrome）、主 wasm 1,561,001 字节（+21,552，≤2MB）。
- 格式互转与识别均已随 DEV-7/DEV-9 落地：`devtools.json.convert`（JSON ↔
  YAML/TOML/XML/CSV/QueryString，vendor yaml-cpp/toml++/pugixml 见
  `core/third_party/` 与 NOTICE）；二维码识别走宿主 BarcodeDetector +
  jsQR 兜底（`workspaces/qr-decode.ts`，不占 wasm）
- 游戏接口（`box_game_*`）与长任务接口（`box_task_*`）契约已定，实现分别等 M3/M4
- 桌面壳（Tauri）工程与 `box_host_call` 桥已就位（`src-tauri/`，v2.1 起；
  `npm run desktop:dev/build`）；移动壳（Capacitor）属后续里程碑

## 目录结构

```text
project/
├─ plan/
│  ├─ 00.百宝箱技术设计方案.md   # 单一事实来源
│  ├─ 01.开发工具设计方案.md     # approved（v2）：五大工具族 + UI 设计系统 + HostBridge；P0/P1 批已落地
│  ├─ 02.游戏盒设计方案.md       # draft：现成项目评估、候选品类、待拍板
│  └─ 03.文件助手设计方案.md     # draft：任务字节通道、核心/宿主落位规则
├─ specs/                     # 实施 spec（按 plan/01 §9 的 DEV 编号）
│  ├─ DEV-6.设计系统与工作台框架.md         # implemented（V2-A，已实施）
│  ├─ DEV-6.设计系统与工作台框架-plan.md    # 实施计划（S1–S9 已完成）
│  ├─ DEV-7.JSON实验室.md                   # implemented（V2-B，已实施）
│  ├─ DEV-7.JSON实验室-plan.md              # 实施计划（已完成）
│  ├─ DEV-8.编码与加解密套件.md             # implemented（V2-B，已实施：codec 扩展/AES-GCM/ASN.1 证书/安全工作台/JWT RS-ES）
│  ├─ DEV-8.编码与加解密套件-plan.md        # 实施计划（已完成）
│  ├─ DEV-9.二维码工作室.md                 # implemented（V2-D，已实施：模板/样式/导出/识别/历史/批量）
│  │  ├─ DEV-9.二维码工作室-plan.md         # 实施计划（已完成）
│  ├─ DEV-10.网络工具与宿主能力桥.md        # implemented（V2-E A 批已实施：network.ip/url 核心 + HostBridge + 四宿主模块；B 批待 Rust）
│  ├─ DEV-10.网络工具与宿主能力桥-plan.md   # 实施计划（A 批已完成；B 批待 Rust 工具链另行立项）
│  ├─ DEV-11.接口调试客户端.md              # implemented（V2-F A 批已实施：devtools.curl + api 分类 + ApiClient 工作台；B 批待桌面壳）
│  ├─ DEV-11.接口调试客户端-plan.md         # 实施计划（A 批已完成；B 批待桌面壳另行立项）
│  ├─ DEV-12.商业化打磨与测试.md            # implemented（V2-G A 批已实施：设置页/数据导出清除/a11y+对比度/性能护栏/快捷键）
│  ├─ DEV-12.商业化打磨与测试-plan.md       # 实施计划（A 批已完成；B 批 e2e/桌面兼容另行立项）
│  ├─ DEV-13.多媒体引擎基座与图片工坊.md    # implemented（V3-A：media.image.inspect + image-studio 工作台 + 批次二 zip/自由裁剪）
│  ├─ DEV-14.音频工坊P0.md                  # implemented（V3-B：音频工坊 5 操作，WebAudio 解码 + WAV/MP3 输出；mediabunny 随 DEV-15）
│  ├─ DEV-15.工具收敛与新增.md              # implemented（模块收敛 hidden + P0 四项 text.case/text.diff/calc.color/timestamp 反解析 + P1 四项 text.clean/network.status/calc.datecalc/devtools.lorem；media.image2base64 取消）
│  └─ DEV-16.视频工坊P0.md                  # implemented（V3-C：六 op 转换/裁剪/合并/压缩/截帧/去音轨，mediabunny 懒加载 + Worker 分派 + extract 升级 M4A 直通/OGG·AAC）
│  └─ DEV-17.图片与音频工坊P1.md            # implemented（V3-D：图片 P1 七项滤镜/水印/图标/拼图/切图/取色/SVG + 音频 P1 五项变速/混音/静音/标签/铃声，manifest 23 条）
│  ├─ DEV-18.视频工坊P1.md                  # implemented（V3-E：画面/GIF/变速/水印/雪碧图/分段切割，帧变换管线 + gifenc，manifest 30 条）
│  └─ DEV-19.媒体工坊信息架构与架构重构.md  # implemented（V3-F：分类页三张工坊入口卡 + 工具可搜直达、media/ 共享层、注册表驱动、统一文件槽与结果区）
│  └─ DEV-20.媒体P2与商业化打磨.md          # implemented（V3-G：预设系统 + 粘贴导入 + 媒体结果占用治理；动图拆帧/合成 GIF/相似图检测/图片对比/锐化/ID3 写回；manifest 媒体宿主 43 条）
│  └─ DEV-21.媒体分类体系与命名整理.md      # implemented（V4-A：四槽位 MediaSlot + 固定组序 + 槽位展示名覆盖；trim/crop/merge/resize 去歧义标题，plan/05 第一期）
│  └─ DEV-22.媒体质量基线与黄金夹具.md      # implemented（V4-B：fixtures/media 黄金夹具 + ctest/vitest 夹具回归 + errors.ts 12 码初稿 + Node/浏览器基准 + quality/ 报告模板）
│  └─ DEV-23.媒体工作台UI重设计·布局原语与新壳.md  # implemented（V4-C：七原语 + MediaWorkbench 新壳 + StudioShell 槽位契约双轨 + 图片压缩试点，plan/05 Phase 1）
│  └─ DEV-24.媒体工作台UI重设计·三族迁移与收尾.md  # implemented（V4-D：对比泛化 + 队列逐项重试 + aria 增量；Tab 拆分与壳退场挂起待冒烟拍板）
│  └─ DEV-25.C++媒体功能库化与独立wasm模块基座.md  # implemented（V4-E：media 三域分层 + L1 audio wasm 基座 + TS 会话/Worker/取消 + 对齐单测 diff=0，plan/05 Phase 2）
│  └─ DEV-26.C++媒体热路径扩面.md  # implemented（V4-E：L1 扩面 image 滤镜/锐化 + audio peaks，ToUint8Clamp 半位到偶与 alpha 保留口径，对齐单测，plan/05 Phase 2）
│  └─ DEV-27.商业化发布门禁.md  # implemented（V4-F：错误码全路径归一 + Playwright 系统 Chrome e2e + 内核矩阵/审计/发布清单留档 + 许可呈现，plan/05 Phase 3）
│  └─ DEV-28.媒体信息与嗅探补全.md  # implemented（V4-G：统一格式嗅探 + 音频/视频信息工具 + DEV-26 顺延项核实回流，plan/05 Phase 2 收尾）
│  └─ DEV-29.可访问性自动化与文档实况对齐.md  # implemented（V4-F 回访：axe e2e 三页扫描 + FileSlot aria-live + README 实况对齐）
│  └─ DEV-30.常见加解密算法补全.md  # implemented（DES/3DES/RC4/SM4/SM3 核心自研 + security.legacy/security.sm + 对称区算法下拉 + 哈希工具 SM3，plan/06 v3）
├─ core/                      # C++ 核心
│  ├─ include/box/box.h      # C ABI 契约头（唯一稳定边界）
│  ├─ src/
│  │  ├─ abi/                 # box_api.cpp（ABI 实现 + manifest）+ registry.hpp
│  │  ├─ support/             # json + hash（MD5/SHA-1/224/256/384/512/HMAC/CRC32；前四者与 CRC32 由 yc_common 提供）
│  │  │                       # + codec.hpp（base64/hex 统一走 yc_codec）+ numparse.hpp（非抛异常数字解析）
│  │  │                       # + datetime.hpp（公历 → epoch 纯算术，免 timegm）
│  │  │                       # + crypto（AES-128/192/256 CBC/CTR/ECB/GCM、CryptoJS 信封、PBKDF2）
│  │  │                       # + asn1（DER/PEM/X.509/PKCS 解析）
│  │  ├─ modules/
│  │  │  ├─ devtools/         # hello / json / json.diff / json.codegen / hash
│  │  │  │                    # / codec / uuid / timestamp / qrcode / jwt
│  │  │  │                    # / regex / cron
│  │  │  ├─ security/         # aes / kdf / key.info / legacy（DES/3DES/RC4 + SM4）
│  │  │  ├─ network/          # ip（info/cidr/convert）/ url（拆解）——离线纯函数
│  │  │  ├─ calc/             # radix / unit / color（WCAG 对比度）
│  │  │  ├─ media/            # image.inspect（头部/EXIF 摘要解析；重处理在宿主 Worker，见 plan/04）
│  │  │  └─ text/             # wordcount / passgen / case（命名风格）/ diff（行级对比）
│  ├─ third_party/            # nlohmann/json / qrcodegen / tiny-aes + NOTICE.md（来源/版本/许可/本地补丁）
│  ├─ tests/                  # GoogleTest
│  └─ apps/smoke.cpp          # 冒烟程序
├─ frontend/                  # npm workspaces 根
│  ├─ packages/box-bridge/    # wasm 桥（六端同一份 TS，无生成文件，factory 注入，
│  │                          # invoke 自动注入 _box_entropy 熵）
│  │                          # + host-bridge.ts：宿主能力桥（HostCallError 七码 +
│  │                          # createWebHostBridge：net.http.request/net.dns.resolve/
│  │                          # net.rdap.lookup）+ registerHostModules 宿主模块合并
│  └─ apps/web/               # Vue3 + Vite 主站（hash 路由 /、/c/:分类、/t/:工具）
│                             # host/registry.ts 四宿主模块（network.dns/rdap/
│                             # http.inspect/domain）+ DnsLab/DomainLab 工作台；
│                             # ToolView 按 impl 分派（core=wasm / host=HostBridge）
├─ scripts/
│  ├─ build.sh                # 核心：配置 + 构建 + 单测 + 冒烟
│  └─ build-wasm.sh           # wasm：先出 yc_common 的 wasm 静态库，再把核心 → apps/web 所需的 js 胶水 + wasm 二进制
├─ emsdk/                      # Emscripten SDK（gitignore，不入库）
└─ build/                      # CMake 构建产物（gitignore，不入库；build/yc-wasm-dist 为 yc_common wasm 产物）
```

> 核心依赖同级目录的 `packages/common_abi`（yc_common：codec / hash / log）。原生构建由 CMake
> 自动链入源码树；wasm 构建由 `build-wasm.sh` 先调用其出包脚本。也可用 `YC_COMMON_DIR`
> 指向别处的 common_abi。

前端产物（均在 `frontend/apps/web/`，gitignore 不入库）：
`src/wasm/box_core.js`（ESM 工厂）+ `public/wasm/box_core.wasm`（运行期从 `BASE_URL+wasm/` 加载）。

## 快速开始

```bash
# 核心：配置 + 构建 + 272 个单测 + 冒烟（要求 CMake ≥ 3.21、C++17；依赖同级 ../common_abi 与 ../common_core 源码树）
./scripts/build.sh

# wasm：先出 yc_common 的 wasm 静态库，再编译核心为 web 应用产物（要求 emsdk/ 已装好，或系统有 emcc）
./scripts/build-wasm.sh

# 前端：首次先在 frontend/ 下 npm install，然后
cd frontend/apps/web && npm run dev     # http://localhost:5180
```

## 桌面端调试（macOS arm64 等）

桌面壳（Tauri）已创建（`frontend/apps/web/src-tauri/`，见下「桌面窗口调试」），目前分两层：

**1. 核心原生调试（现在可用）**——`./scripts/build.sh` 用本机编译器出原生二进制，
产物是 arm64 Mach-O（Debug），可直接下断点：

```bash
./scripts/build.sh                      # 配置 + 构建 + 77 个单测 + 冒烟
cmake --build build -j8 && ./build/box_smoke   # 改代码后增量构建，不重跑单测
lldb build/box_tests -- --gtest_filter='ModulesTest.*'   # 断点在 core/src/ 里直接生效
```

**2. 桌面窗口调试（Tauri 壳已搭好，需 Rust 工具链）**——壳在
`frontend/apps/web/src-tauri/`（极薄：无业务代码，窗口标题「百宝箱」）。
未装 Rust 时先 `brew install rustup && rustup-init` 或 `curl https://sh.rustup.rs | sh`
（Tauri 2.13 生成的工程要求 Rust ≥ 1.92，装最新稳定版即可），然后：

```bash
cd packages/project/frontend/apps/web
npm run desktop:dev     # 原生窗口 + 前端热更新（= tauri dev，先起 vite 再编译 Rust）
npm run desktop:build   # 出 .app/.dmg（= tauri build，产物在 src-tauri/target/release/bundle/）
```

首次编译要联网拉 crates（约几分钟）；之后增量编译。Web 检查器可调 wasm。
注意：macOS 上 Tauri 用 WKWebView（不是 Chromium），`showSaveFilePicker` 等仅在 Chromium 的
API 不可用（文件保存已走壳桥 `box_host_call('file.save')`，见
`packages/design/v2.6.0/plan-0-project-desktop-host-bridge.md`）。

**最快的 UI 调试循环仍是浏览器**：`npm run dev` + 改核心后跑 `./scripts/build-wasm.sh`。

## 新增一个工具模块

1. 在 `core/src/modules/<分类>/` 写实现 + `BOX_REGISTER_MODULE`（参考 `hello.cpp`）
2. 在 `core/CMakeLists.txt` 的 `add_library(box_core OBJECT ...)` 里加一行源文件
3. 补一个 `tests/` 用例；跑 `./scripts/build.sh`
4. 跑 `./scripts/build-wasm.sh` 重建 wasm——前端零改动，工具页按 manifest schema 自动渲染

## 已知取舍

- JSON 工具族已直用 nlohmann/json（`ordered_json` 保序，数字保真：≤uint64 整数
  精确、浮点最短往返；超 uint64 整数失去原文、无 JSON5 宽松读，`lenient` 参数
  降级为明确报错）；ABI 层与 manifest 仍用内置 `box::json::Value`（保序、零依赖），
  两条路径职责不同；wasm 构建因 nlohmann/qrcodegen 依赖异常传播新增 `-fexceptions`
- tiny-AES 的 `aes.h` 有本地补丁（`AES128` 宏改 ifndef 包裹），见 `core/third_party/NOTICE.md`
- `box_game_*` / `box_task_*` 为契约桩实现，返回 `BOX_ERR_NOT_FOUND` / NULL
- wasm 导出全部 `box_*` 接口（含 game/task），但桥接层 M1 只封装 list/invoke
