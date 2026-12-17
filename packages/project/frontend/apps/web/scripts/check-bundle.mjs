// 体积门禁：入口 JS ≤300KB raw；所有 chunk ≤1MB；CodeMirror 不在入口静态依赖里
// 依据 vite build.manifest 产物 dist/.vite/manifest.json（DEV-6 spec §7）
import { readFileSync, statSync } from 'node:fs'
import { resolve, dirname } from 'node:path'
import { fileURLToPath } from 'node:url'

const appRoot = resolve(dirname(fileURLToPath(import.meta.url)), '..')
const distRoot = resolve(appRoot, 'dist')
const LIMIT_ENTRY = 300 * 1024
const LIMIT_CHUNK = 1024 * 1024

const manifest = JSON.parse(readFileSync(resolve(distRoot, '.vite/manifest.json'), 'utf8'))
const entry = manifest['index.html']
if (!entry?.file) {
  console.error('check-bundle: manifest.json 缺少 index.html 入口')
  process.exit(1)
}

function sizeOf(key) {
  const item = manifest[key]
  return item?.file ? statSync(resolve(distRoot, item.file)).size : 0
}

const rows = []
let failed = false

const entrySize = statSync(resolve(distRoot, entry.file)).size
rows.push(['entry(index.html)', entry.file, entrySize, LIMIT_ENTRY])
if (entrySize > LIMIT_ENTRY) failed = true

for (const [key, item] of Object.entries(manifest)) {
  if (key === 'index.html') continue
  const size = sizeOf(key)
  rows.push([key, item.file, size, LIMIT_CHUNK])
  if (size > LIMIT_CHUNK) failed = true
}

// CodeMirror 不允许出现在入口的静态 import 链里
const entryImports = (entry.imports ?? []).map((k) => manifest[k]?.file ?? '')
if (entryImports.some((f) => f.includes('codemirror') || f.includes('CodeEditor'))) {
  console.error('check-bundle: CodeMirror/CodeEditor 出现在入口静态依赖里')
  failed = true
}
if (!Object.values(manifest).some((item) => /CodeEditor/.test(item.file ?? ''))) {
  console.error('check-bundle: 未发现 CodeEditor 异步 chunk（懒加载失效？）')
  failed = true
}

console.log('--- 体积门禁 ---')
for (const [name, file, size, limit] of rows) {
  const mark = size > limit ? '✗' : '✓'
  console.log(`${mark} ${name} ${file} ${(size / 1024).toFixed(1)}KB / ${(limit / 1024).toFixed(0)}KB`)
}
console.log(`--- 入口静态依赖: ${entryImports.join(', ') || '(无)'}`)

if (failed) process.exit(1)
