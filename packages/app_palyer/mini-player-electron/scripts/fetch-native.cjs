#!/usr/bin/env node
/*
 * scripts/fetch-native.cjs —— 为应用准备 yc_common 共享库
 *
 * 来源（按顺序）：
 *   1. YC_COMMON_BUILD_DIR 指向的已有产物目录（CI 上用预构建产物时设置）
 *   2. packages/common_abi 的构建目录 build/electron（没有则调用 build-native.cjs 构建）
 *
 * 用法：
 *   node scripts/fetch-native.cjs                  # 当前平台 → resources/native/
 *   node scripts/fetch-native.cjs --universal      # darwin: arm64 + x86_64 合并的 fat dylib
 *   node scripts/fetch-native.cjs --all            # 由 YC_COMMON_MULTI_DIR 带入全部平台（见下）
 *
 * --all 的目录约定：YC_COMMON_MULTI_DIR/<platform-arch>/<lib>，目录名与 Electron 的
 * ${process.platform}-${process.arch} 一致（darwin-arm64 / linux-x64 / win32-x64 ...），
 * loader.ts 运行时按此挑选。CI 上在各平台分别构建后归档到该布局即可。
 */

const { execFileSync, spawnSync } = require('node:child_process');
const fs = require('node:fs');
const path = require('node:path');

const ROOT = path.resolve(__dirname, '..');
const ABI_DIR = process.env.YC_COMMON_DIR || path.resolve(ROOT, '..', '..', 'common_abi');
const DEST = path.join(ROOT, 'resources', 'native');

const argv = process.argv.slice(2);
const WANT_ALL = argv.includes('--all');
const WANT_UNIVERSAL = argv.includes('--universal');

const TAG = `${process.platform}-${process.arch}`;
const LIBNAME =
  process.platform === 'win32'  ? 'yc_common.dll'
  : process.platform === 'darwin' ? 'libyc_common.dylib'
  : 'libyc_common.so';

const isPlatformDir = (d) =>
  /^(darwin|linux|win32)-(arm64|x64|ia32)$/.test(d);

function copyLib(src, destDir) {
  if (!fs.existsSync(src)) return false;
  fs.mkdirSync(destDir, { recursive: true });
  // copyFile 跟随符号链接，取到的是真实文件而非 libyc_common.1.dylib 链接
  fs.copyFileSync(src, path.join(destDir, LIBNAME));
  return true;
}

function buildDir(universal) {
  if (process.env.YC_COMMON_BUILD_DIR) return process.env.YC_COMMON_BUILD_DIR;
  return path.join(ABI_DIR, 'build', universal ? 'electron-universal' : 'electron');
}

function buildFromSource() {
  console.log(`[fetch-native] ${TAG} 无现成产物 → 源码构建 ...`);
  const args = [path.join(__dirname, 'build-native.cjs')];
  if (WANT_UNIVERSAL) args.push('--universal');
  const r = spawnSync(process.execPath, args, { stdio: 'inherit' });
  if (r.status !== 0) {
    console.error(`[fetch-native] 源码构建失败（exit ${r.status}）`);
    process.exit(r.status ?? 1);
  }
}

fs.mkdirSync(DEST, { recursive: true });

// ============ --all：携带全部平台 ============
if (WANT_ALL) {
  const multi = process.env.YC_COMMON_MULTI_DIR;
  if (!multi || !fs.existsSync(multi)) {
    console.error('[fetch-native] --all 需要设置 YC_COMMON_MULTI_DIR（<platform-arch>/<lib> 布局的多平台产物目录）');
    process.exit(1);
  }
  const dirs = fs.readdirSync(multi).filter((d) =>
    isPlatformDir(d) && fs.statSync(path.join(multi, d)).isDirectory());
  if (dirs.length === 0) {
    console.error(`[fetch-native] ${multi} 下没有 <platform-arch>/ 子目录`);
    process.exit(1);
  }
  for (const d of dirs) copyLib(path.join(multi, d, LIBNAME), path.join(DEST, d));
  // 根目录同时放当前平台的，兼容 smoke-test 等直接加载路径
  copyLib(path.join(multi, TAG), DEST);
  console.log(`[fetch-native] --all done: ${dirs.join(', ')} → resources/native/<tag>/`);
  console.log(`[fetch-native] 运行时由 loader 按 ${TAG} 自动挑选`);
  process.exit(0);
}

// ============ --universal / 默认：当前平台 ============
if (WANT_UNIVERSAL && process.platform !== 'darwin') {
  console.log('[fetch-native] --universal 仅 darwin 有意义，按当前平台处理');
}

const src = path.join(buildDir(WANT_UNIVERSAL), LIBNAME);
if (process.env.YC_COMMON_BUILD_DIR) {
  // 外部产物目录：只复制，不触发构建
  if (!copyLib(src, DEST)) {
    console.error(`[fetch-native] ${src} 不存在`);
    process.exit(1);
  }
} else {
  // 自建目录：始终走一次 cmake（增量构建很快），避免拿到过期产物
  buildFromSource();
  if (!copyLib(src, DEST)) {
    console.error(`[fetch-native] 构建后仍未找到产物: ${src}`);
    process.exit(1);
  }
}
console.log(`[fetch-native] ✓ ${TAG} ${WANT_UNIVERSAL ? '(universal) ' : ''}→ ${path.join(DEST, LIBNAME)}`);
