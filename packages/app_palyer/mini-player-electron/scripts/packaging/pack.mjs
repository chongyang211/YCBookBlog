#!/usr/bin/env node
/*
 * scripts/packaging/pack.mjs —— 打包编排：fetch-native → electron-vite build → electron-builder → 产物检查
 *
 * 用法：
 *   node scripts/packaging/pack.mjs --target=mac      # dmg（universal：先构建 arm64+x86_64 fat dylib）
 *   node scripts/packaging/pack.mjs --target=win      # nsis x64（mac 主机交叉构建）
 *   node scripts/packaging/pack.mjs --help
 *
 * 可选开关：
 *   --skip-native   跳过 fetch-native（resources/native 已就绪时）
 *   --skip-build    跳过 electron-vite build（out/ 已就绪时）
 *
 * 产物检查（轻量，存在性 + 关键布局，不做体积门禁）：
 *   - dist/ 下存在 .dmg（mac）/ "Setup .exe"（win）
 *   - app.asar.unpacked/ 下存在 koffi 原生模块（smartUnpack 验证）
 *   - 原生库在 extraResources 布局位（Contents/Resources/native），不在 asar/unpack 内
 *   - 打印 dist 产物体积
 *
 * 安全提示：ad-hoc/未签名。macOS 首次打开有 Gatekeeper 提示（右键打开或 xattr -cr 解除）；
 * Windows 有 SmartScreen 提示（仍可运行）。正式分发需配证书 + 公证/签名。
 */

import { execFileSync, spawnSync } from 'node:child_process';
import fs from 'node:fs';
import path from 'node:path';
import { fileURLToPath } from 'node:url';

const ROOT = path.resolve(path.dirname(fileURLToPath(import.meta.url)), '..', '..');
const DIST = path.join(ROOT, 'dist');

const argv = process.argv.slice(2);
if (argv.includes('--help') || argv.includes('-h')) {
  console.log(`用法: node scripts/packaging/pack.mjs --target=mac|win [--skip-native] [--skip-build]

--target=mac   产出 dist/MiniPlayer-<ver>-universal.dmg（mac 上先现场构建 universal 原生库）
--target=win   产出 dist/MiniPlayer Setup <ver>.exe（mac 主机可交叉构建 nsis x64；
               产物需在真实 Windows 上验证，本脚本只保证构建成功）
--skip-native  跳过 fetch-native（resources/native 已就绪）
--skip-build   跳过 electron-vite build`);
  process.exit(0);
}

const target = argv.find((a) => a.startsWith('--target='))?.slice('--target='.length);
if (target !== 'mac' && target !== 'win') {
  console.error('[pack] 需要且仅需要一个 --target=mac|win（--help 查看用法）');
  process.exit(1);
}
const skipNative = argv.includes('--skip-native');
const skipBuild = argv.includes('--skip-build');

const LIB = target === 'win' ? 'yc_common.dll' : 'libyc_common.dylib';
const step = (msg) => console.log(`\n[pack] ▶ ${msg}`);
const run = (cmd, args, opts = {}) => {
  console.log(`[pack] $ ${cmd} ${args.join(' ')}`);
  execFileSync(cmd, args, { cwd: ROOT, stdio: 'inherit', ...opts });
};

// ---------- 1. 原生库 ----------
if (target === 'mac') {
  if (!skipNative) {
    step('fetch-native --universal（拉取/构建 universal yc_common）');
    run('node', ['scripts/fetch-native.cjs', '--universal']);
  }
} else {
  // darwin 主机交叉出 win 包：fetch-native 只认主机平台（darwin→dylib），win 的
  // yc_common.dll 取 common_abi 的 mingw 交叉构建产物（build_all.sh win-x64 产出）
  step('staging win 原生库（yc_common.dll ← common_abi 交叉构建产物）');
  const dll = path.join(ROOT, 'resources', 'native', 'yc_common.dll');
  if (!fs.existsSync(dll)) {
    const candidates = [
      process.env.YC_COMMON_WIN_DIR,
      path.resolve(ROOT, '..', '..', 'common_abi', 'build', 'yc-win-x64'),
    ].filter(Boolean);
    const src = candidates.map((c) => path.join(c, 'yc_common.dll')).find((p) => fs.existsSync(p));
    if (!src) {
      console.error(`[pack] ✗ 找不到 yc_common.dll（查找过：${candidates.join('、')}）——先在 common_abi 跑 bash scripts/build_package/build_all.sh win-x64，或设 YC_COMMON_WIN_DIR`);
      process.exit(1);
    }
    fs.mkdirSync(path.dirname(dll), { recursive: true });
    fs.copyFileSync(src, dll);
    console.log(`[pack] 已复制 ${src} → resources/native/yc_common.dll`);
  }
}
const nativeLib = path.join(ROOT, 'resources', 'native', LIB);
if (!fs.existsSync(nativeLib)) {
  console.error(`[pack] ✗ 原生库缺失: ${nativeLib} —— 先运行 pnpm prepare:native${target === 'mac' ? ':universal' : ''}（原生库缺失时拒绝出"假成功"包）`);
  process.exit(1);
}

// ---------- 2. 渲染/主进程构建 ----------
if (!skipBuild) {
  step('electron-vite build（out/ 三段产物）');
  run('pnpm', ['exec', 'electron-vite', 'build']);
}

// ---------- 3. electron-builder ----------
step(`electron-builder --${target}`);
run('pnpm', ['exec', 'electron-builder', `--${target}`]);

// ---------- 4. 产物检查 ----------
step('产物健全性检查');

const fails = [];
const ok = (cond, msg) => { console.log(`  ${cond ? '✓' : '✗'} ${msg}`); if (!cond) fails.push(msg); };

const files = fs.existsSync(DIST) ? fs.readdirSync(DIST) : [];
const artifact = target === 'mac'
  ? files.find((f) => f.endsWith('.dmg'))
  : files.find((f) => f.endsWith('.exe'));
ok(artifact, `dist/ 存在安装包产物（${target === 'mac' ? '.dmg' : '.exe'}）${artifact ? `: ${artifact}` : ''}`);

// koffi 原生模块应被 smartUnpack 解出
const unpackedRoot = (() => {
  if (target === 'mac') {
    const app = fs.readdirSync(DIST).flatMap((d) => {
      const p = path.join(DIST, d);
      if (!fs.statSync(p).isDirectory()) return [];
      const inner = path.join(p, target === 'mac' ? 'MiniPlayer.app' : '');
      return fs.existsSync(inner) ? [inner] : [];
    });
    return app[0] ? path.join(app[0], 'Contents', 'Resources', 'app.asar.unpacked') : null;
  }
  return path.join(DIST, 'win-unpacked', 'resources', 'app.asar.unpacked');
})();

if (unpackedRoot && fs.existsSync(unpackedRoot)) {
  const koffiDir = path.join(unpackedRoot, 'node_modules', 'koffi', 'build', 'koffi');
  const koffiPlats = fs.existsSync(koffiDir) ? fs.readdirSync(koffiDir) : [];
  const hasNode = koffiPlats.some((p) => fs.existsSync(path.join(koffiDir, p, 'koffi.node')));
  ok(hasNode, `koffi 原生模块已解包（app.asar.unpacked/node_modules/koffi/build/koffi/<平台>/koffi.node：${koffiPlats.join(', ') || '无'}）`);
} else {
  ok(false, `未找到 app.asar.unpacked（预期位置 ${unpackedRoot ?? '?' }）`);
}

// 原生库应在 extraResources 布局位，且不在 asar/unpack 内
if (unpackedRoot) {
  const appResources = path.dirname(unpackedRoot);
  const nativeDir = path.join(appResources, 'native');
  ok(fs.existsSync(path.join(nativeDir, LIB)), `原生库在 extraResources 布局位（Resources/native/${LIB}）`);
  ok(!fs.existsSync(path.join(unpackedRoot, 'native')), 'asar.unpacked 内不含 native（原生库只走 extraResources）');
}

// 体积打印（不做门禁）
if (fs.existsSync(DIST)) {
  const du = spawnSync('du', ['-sh', DIST], { encoding: 'utf8' });
  if (du.status === 0) console.log(`  ℹ dist/ 总体积: ${du.stdout.trim().split('\t')[0]}`);
  for (const f of files) {
    const p = path.join(DIST, f);
    const st = fs.statSync(p);
    if (st.isFile()) console.log(`  ℹ ${f}: ${(st.size / 1024 / 1024).toFixed(1)} MB`);
  }
}

if (fails.length) {
  console.error(`\n[pack] ✗ 产物检查未通过（${fails.length} 项）：\n  - ${fails.join('\n  - ')}`);
  process.exit(1);
}
console.log(`\n[pack] ✓ 打包完成：dist/${artifact}`);
if (target === 'win') {
  console.log('[pack] ℹ 该 exe 未在真实 Windows 环境验证，请在 Windows 主机安装冒烟（SmartScreen 提示为未签名预期行为）');
}
