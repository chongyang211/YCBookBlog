#!/usr/bin/env node
/*
 * scripts/smoke-test.mjs —— 不启动 Electron，直接用 node 加载 yc_common，验证 FFI 通路
 *
 * 运行：node scripts/smoke-test.mjs [可选: 要探测的媒体文件路径...]
 *
 * 加载的是 resources/native/ 下当前平台的产物（pnpm prepare:native 会准备好）。
 * 这里直接使用 packages/common_abi/bindings/typescript 的绑定，与主进程用的是同一份代码。
 */

import koffi from 'koffi';
import path from 'node:path';
import fs from 'node:fs';
import { fileURLToPath } from 'node:url';
import { loadYcCommon } from '../../../common_abi/bindings/typescript/yc_common.ts';

const ROOT = path.resolve(path.dirname(fileURLToPath(import.meta.url)), '..');
const platform = process.platform;
const libName = platform === 'win32'  ? 'yc_common.dll'
              : platform === 'darwin' ? 'libyc_common.dylib'
                                      : 'libyc_common.so';
const libPath = path.resolve(ROOT, 'resources', 'native', libName);

if (!fs.existsSync(libPath)) {
  console.error(`✗ Shared library not found: ${libPath}`);
  console.error(`  请先运行: pnpm prepare:native`);
  process.exit(1);
}

console.log(`→ loading: ${libPath}`);
let yc;
try {
  yc = loadYcCommon(koffi, koffi.load(libPath));
} catch (e) {
  console.error(`✗ load failed: ${e.message}`);
  process.exit(1);
}

console.log(`✓ loaded`);
console.log(`  version: ${yc.version()}`);

const flac = Buffer.from('fLaC\0\0\0\0', 'latin1');
console.log(`  probeBytes('fLaC…') = ${yc.media.probeBytes(flac)}`);
const lrc = yc.media.parseLrc('[ti:smoke]\n[00:01.00]line one\n[00:02.50]line two\n');
console.log(`  parseLrc → ${lrc.length} lines, indexAt(2000) = ${yc.media.lrcIndexAt(lrc, 2000)}`);

const targets = process.argv.slice(2);
if (targets.length === 0) {
  console.log(`\n提示：传入媒体文件路径可测试标签读取，例如：`);
  console.log(`  node scripts/smoke-test.mjs ~/Music/test.mp3`);
} else {
  for (const file of targets) {
    if (!fs.existsSync(file)) {
      console.log(`  ${file}: 不存在，跳过`);
      continue;
    }
    console.log(`\n  ${path.basename(file)}`);
    console.log(`    probe = ${yc.media.probeFile(file)}`);
    const info = yc.media.readInfo(file, true);
    if (!info) {
      console.log(`    readInfo 失败: ${yc.lastError()}`);
      continue;
    }
    console.log(`    title='${info.title}' artist='${info.artist}' album='${info.album}'`);
    console.log(`    duration=${info.durationMs}ms rate=${info.sampleRate} channels=${info.channels} cover=${info.cover ? info.cover.length + 'B ' + info.coverMime : 'none'}`);
  }
}
