#!/usr/bin/env node
/*
 * scripts/build-native.cjs —— 构建 yc_common 共享库（供本应用使用）
 *
 * 用法：
 *   node scripts/build-native.cjs               # 构建当前平台
 *   node scripts/build-native.cjs --universal   # darwin：构建 arm64 + x86_64 合并的 fat dylib
 *   node scripts/build-native.cjs --clean       # 清理构建目录与 resources/native 下的产物
 *
 * 产物位置：resources/native/{libyc_common.so | libyc_common.dylib | yc_common.dll}
 *
 * 环境变量：
 *   YC_COMMON_DIR        common_abi 工程根目录（默认 ../../common_abi，即 packages/common_abi）
 *   YC_COMMON_BUILD_DIR  构建目录（默认 <YC_COMMON_DIR>/build/electron，universal 用 build/electron-universal）
 */

const { spawnSync } = require('node:child_process');
const fs = require('node:fs');
const path = require('node:path');
const os = require('node:os');

const ROOT     = path.resolve(__dirname, '..');
const ABI_DIR  = process.env.YC_COMMON_DIR || path.resolve(ROOT, '..', '..', 'common_abi');
const OUT_DIR  = path.join(ROOT, 'resources', 'native');
const LIBNAME =
  process.platform === 'win32'  ? 'yc_common.dll'
  : process.platform === 'darwin' ? 'libyc_common.dylib'
  : 'libyc_common.so';

if (!fs.existsSync(path.join(ABI_DIR, 'CMakeLists.txt'))) {
  console.error(`[build-native] 未找到 common_abi 工程: ${ABI_DIR}`);
  console.error('  默认约定为 packages/common_abi，或设置环境变量 YC_COMMON_DIR 指向工程根。');
  process.exit(1);
}

const argv = process.argv.slice(2);
const WANT_CLEAN     = argv.includes('--clean');
const WANT_UNIVERSAL = argv.includes('--universal');
const isWin = process.platform === 'win32';

function buildDir(universal) {
  if (process.env.YC_COMMON_BUILD_DIR) return process.env.YC_COMMON_BUILD_DIR;
  return path.join(ABI_DIR, 'build', universal ? 'electron-universal' : 'electron');
}

function run(cmd, args, cwd) {
  console.log(`\n$ ${cmd} ${args.join(' ')}`);
  const r = spawnSync(cmd, args, { stdio: 'inherit', cwd });
  if (r.status !== 0) {
    console.error(`\n✗ Command failed with exit code ${r.status}`);
    process.exit(r.status ?? 1);
  }
}

if (WANT_CLEAN) {
  for (const d of [buildDir(false), buildDir(true)]) {
    if (fs.existsSync(d)) fs.rmSync(d, { recursive: true, force: true });
  }
  if (fs.existsSync(OUT_DIR)) {
    for (const f of fs.readdirSync(OUT_DIR)) {
      if (/\.(so|dylib|dll|lib|exp|pdb)$/.test(f)) {
        fs.rmSync(path.join(OUT_DIR, f));
      }
    }
  }
  console.log('[build-native] ✓ cleaned');
  process.exit(0);
}

if (WANT_UNIVERSAL && process.platform !== 'darwin') {
  console.error('[build-native] --universal 仅 darwin 支持');
  process.exit(1);
}

const BUILD_DIR = buildDir(WANT_UNIVERSAL);
fs.mkdirSync(BUILD_DIR, { recursive: true });

// --- Configure ---
// 只构建应用需要的共享库：关掉静态库 / 测试 / 示例 / 安装规则，媒体模块必须开启。
const cmakeArgs = [
  '-S', ABI_DIR, '-B', BUILD_DIR,
  '-DYC_BUILD_SHARED=ON',
  '-DYC_BUILD_STATIC=OFF',
  '-DYC_BUILD_TESTS=OFF',
  '-DYC_BUILD_EXAMPLES=OFF',
  '-DYC_INSTALL=OFF',
  '-DYC_WITH_MEDIA=ON',
];
if (WANT_UNIVERSAL) cmakeArgs.push('-DCMAKE_OSX_ARCHITECTURES=arm64;x86_64');
if (isWin) {
  // 允许通过环境变量注入 vcpkg
  const toolchain = process.env.VCPKG_ROOT
    ? path.join(process.env.VCPKG_ROOT, 'scripts', 'buildsystems', 'vcpkg.cmake')
    : null;
  if (toolchain && fs.existsSync(toolchain)) {
    cmakeArgs.push(`-DCMAKE_TOOLCHAIN_FILE=${toolchain}`);
  }
  cmakeArgs.push('-A', 'x64');
} else {
  cmakeArgs.push('-DCMAKE_BUILD_TYPE=Release');
}
run('cmake', cmakeArgs, ABI_DIR);

// --- Build ---
const buildArgs = ['--build', BUILD_DIR, '-j', String(os.cpus().length)];
if (isWin) buildArgs.push('--config', 'Release');
run('cmake', buildArgs, ABI_DIR);

// --- Verify output ---
const built = path.join(BUILD_DIR, LIBNAME);
if (!fs.existsSync(built)) {
  console.error(`\n✗ 预期产物未生成: ${built}`);
  process.exit(1);
}
const stat = fs.statSync(built);
console.log(`\n✓ yc_common built`);
console.log(`  Path: ${built}`);
console.log(`  Size: ${(stat.size / 1024).toFixed(1)} KB`);
console.log(`\n下一步：node scripts/fetch-native.cjs   # 复制到 resources/native/`);
