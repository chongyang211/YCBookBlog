<script setup lang="ts">
// qr-studio —— 二维码工作室（DEV-9 F1/F2）：生成 / 模板 / 批量 / 识别 / 历史
// 矩阵由核心 qrcodegen 产出；样式只改渲染层；识别走宿主 BarcodeDetector + jsQR（不占 wasm）
import { computed, onBeforeUnmount, onMounted, reactive, ref, shallowRef, watch } from 'vue'
import { Button, EmptyState, ErrorPanel, Input, QrCanvas } from 'box-ui'
import { getBox } from '../box/loader'
import {
  TEMPLATES,
  buildTemplateFields,
  missingRequired,
  templateById,
  type TemplateDef,
} from './qr-studio/templates'
import { DEFAULT_STYLE, type DotStyle, type FinderStyle } from './qr-studio/render'
import { copyOrDownloadPng, downloadBlob, downloadSvg, pngBlob, svgString } from './qr-studio/export'
import { clearHistory, loadHistory, pushHistory, removeHistory, type QrHistoryEntry } from './qr-studio/history'
import { decodeBlob, decodeFrame, hasBarcodeDetector, openCamera, type DecodeResult } from './qr-decode'

type Section = 'gen' | 'template' | 'batch' | 'scan' | 'history'

const SECTIONS: Array<{ id: Section; label: string }> = [
  { id: 'gen', label: '生成' },
  { id: 'template', label: '内容模板' },
  { id: 'batch', label: '批量生成' },
  { id: 'scan', label: '识别' },
  { id: 'history', label: '历史' },
]

const section = ref<Section>('gen')

async function invokeModule(moduleId: string, request: Record<string, unknown>): Promise<Record<string, unknown>> {
  const b = await getBox()
  return Promise.resolve(b.invoke(moduleId, request)) as Promise<Record<string, unknown>>
}

/* ---- 生成（op=gen） ---- */
const gen = reactive({
  text: '',
  ecc: 'M',
  version: '0',
  margin: '2',
  fg: '#000000',
  bg: '#ffffff',
  dotStyle: 'square' as DotStyle,
  finderStyle: 'square' as FinderStyle,
  logo: '' as string, // dataURL，内存不落盘
})
const genErr = ref('')
const genBusy = ref(false)
const genResult = shallowRef<{ size: number; version: number; ecc: string; modules: string } | null>(
  null,
)
const exportPixels = ref('512')
const exportMsg = ref('')

const style = computed(() => ({
  fg: gen.fg || DEFAULT_STYLE.fg,
  bg: gen.bg || DEFAULT_STYLE.bg,
  dotStyle: gen.dotStyle,
  finderStyle: gen.finderStyle,
  margin: Math.max(0, Number(gen.margin) || 0),
}))

const logoRatioWarn = computed(() => false) // 固定 0.22 比例，恒在阈值内

function onLogoFile(e: Event): void {
  const input = e.target as HTMLInputElement
  const file = input.files?.[0]
  if (!file) return
  const reader = new FileReader()
  reader.onload = () => {
    gen.logo = typeof reader.result === 'string' ? reader.result : ''
    rerender()
  }
  reader.readAsDataURL(file)
}

function clearLogo(): void {
  gen.logo = ''
  rerender()
}

async function runGen(): Promise<void> {
  genErr.value = ''
  exportMsg.value = ''
  if (!gen.text.trim()) {
    genErr.value = '内容不能为空'
    return
  }
  genBusy.value = true
  try {
    const req: Record<string, unknown> = { op: 'gen', text: gen.text, ecc: gen.ecc }
    const v = Number(gen.version) || 0
    if (v > 0) req.version = v
    const r = await invokeModule('devtools.qrcode', req)
    if (r['ok'] === false) {
      genErr.value = String(r['error'] ?? '生成失败')
      genResult.value = null
      return
    }
    genResult.value = r as unknown as { size: number; version: number; ecc: string; modules: string }
    history.value = pushHistory('text', gen.text)
  } catch (e: unknown) {
    genErr.value = e instanceof Error ? e.message : String(e)
  } finally {
    genBusy.value = false
  }
}

/* 预览 canvas：核心模块 result 走 QrCanvas；样式区独立预览也用它（key 触发重绘） */
const previewKey = ref(0)
function rerender(): void {
  previewKey.value++
}

function drawOptsFor(pixels: number) {
  const r = genResult.value
  if (!r) return null
  const units = r.size + style.value.margin * 2
  return {
    modules: r.modules,
    size: r.size,
    scale: pixels / units,
    style: style.value,
    logo: gen.logo || null,
    logoRatio: 0.22,
  }
}

async function onDownloadPng(): Promise<void> {
  const opts = drawOptsFor(Math.max(64, Number(exportPixels) || 512))
  if (!opts) return
  try {
    const blob = await pngBlob(opts, Math.max(64, Number(exportPixels) || 512))
    downloadBlob(blob, 'qrcode.png')
    exportMsg.value = '已下载 PNG'
  } catch (e: unknown) {
    exportMsg.value = e instanceof Error ? e.message : String(e)
  }
}

async function onCopyPng(): Promise<void> {
  const pixels = Math.max(64, Number(exportPixels) || 512)
  const opts = drawOptsFor(pixels)
  if (!opts) return
  try {
    exportMsg.value = await copyOrDownloadPng(opts, pixels, 'qrcode.png')
  } catch (e: unknown) {
    exportMsg.value = e instanceof Error ? e.message : String(e)
  }
}

function onDownloadSvg(): void {
  const r = genResult.value
  if (!r) return
  const units = r.size + style.value.margin * 2
  const scale = Math.max(64, Number(exportPixels) || 512) / units
  downloadSvg(svgString({ modules: r.modules, size: r.size, scale, style: style.value }), 'qrcode.svg')
  exportMsg.value = '已下载 SVG（矢量，不含位图 Logo）'
}

/* ---- 内容模板（op=template） ---- */
const tplId = ref('wifi')
const tpl = computed<TemplateDef>(() => templateById(tplId.value) ?? TEMPLATES[0])
const tplForm = reactive<Record<string, string>>({})
const tplErr = ref('')
const tplPayload = ref('')
watch(tplId, () => {
  for (const k of Object.keys(tplForm)) delete tplForm[k]
  tplPayload.value = ''
  tplErr.value = ''
})
async function runTemplate(): Promise<void> {
  tplErr.value = ''
  tplPayload.value = ''
  const miss = missingRequired(tpl.value, tplForm)
  if (miss.length) {
    tplErr.value = '必填项缺失：' + miss.join('、')
    return
  }
  try {
    const r = await invokeModule('devtools.qrcode', {
      op: 'template',
      type: tpl.value.id,
      fields: buildTemplateFields(tpl.value, tplForm),
    })
    if (r['ok'] === false) {
      tplErr.value = String(r['error'] ?? '模板生成失败')
      return
    }
    tplPayload.value = String(r['text'] ?? '')
    gen.text = tplPayload.value
    section.value = 'gen'
    await runGen()
  } catch (e: unknown) {
    tplErr.value = e instanceof Error ? e.message : String(e)
  }
}

/* ---- 批量生成 ---- */
const batch = reactive({ text: '', ecc: 'M' })
const batchErr = ref('')
const batchItems = shallowRef<Array<{ text: string; modules: string; size: number }>>([])
async function runBatch(): Promise<void> {
  batchErr.value = ''
  batchItems.value = []
  const lines = batch.text
    .split('\n')
    .map((s) => s.trim())
    .filter((s) => s.length > 0)
  if (!lines.length) {
    batchErr.value = '每行一条内容，至少需要一行'
    return
  }
  if (lines.length > 50) {
    batchErr.value = '单次最多 50 条（浏览器渲染上限）'
    return
  }
  try {
    const b = await getBox()
    const out: Array<{ text: string; modules: string; size: number }> = []
    for (const line of lines) {
      const r = (await Promise.resolve(
        b.invoke('devtools.qrcode', { op: 'gen', text: line, ecc: batch.ecc }),
      )) as Record<string, unknown>
      if (r['ok'] === false) {
        batchErr.value = `「${line}」生成失败：${String(r['error'])}`
        return
      }
      out.push({
        text: line,
        modules: String(r['modules']),
        size: Number(r['size']),
      })
    }
    batchItems.value = out
  } catch (e: unknown) {
    batchErr.value = e instanceof Error ? e.message : String(e)
  }
}
async function onBatchDownload(item: { text: string; modules: string; size: number }, i: number): Promise<void> {
  const units = item.size + style.value.margin * 2
  const pixels = Math.max(64, Number(exportPixels) || 512)
  const blob = await pngBlob(
    {
      modules: item.modules,
      size: item.size,
      scale: pixels / units,
      style: style.value,
      logo: null,
      logoRatio: 0,
    },
    pixels,
  )
  downloadBlob(blob, `qrcode-${i + 1}.png`)
}

/* ---- 识别（宿主） ---- */
const scanErr = ref('')
const scanBusy = ref(false)
const scanResult = shallowRef<DecodeResult | null>(null)
const parsed = shallowRef<Record<string, unknown> | null>(null)
const videoEl = ref<HTMLVideoElement | null>(null)
const cameraOn = ref(false)
let stream: MediaStream | null = null
let rafId = 0
const detectorOk = hasBarcodeDetector()

async function parseKind(text: string): Promise<void> {
  parsed.value = null
  try {
    const r = await invokeModule('devtools.qrcode', { op: 'parse', text })
    if (r['ok'] !== false) parsed.value = r
  } catch {
    // 类型识别失败不影响原文展示
  }
}

async function handleFile(file: File): Promise<void> {
  scanErr.value = ''
  scanResult.value = null
  parsed.value = null
  stopCamera()
  scanBusy.value = true
  try {
    const res = await decodeBlob(file)
    if (!res) {
      scanErr.value = '未在图片中识别到二维码（可尝试更清晰的截图）'
      return
    }
    scanResult.value = res
    await parseKind(res.text)
  } catch (e: unknown) {
    scanErr.value = e instanceof Error ? e.message : String(e)
  } finally {
    scanBusy.value = false
  }
}

function onScanFile(e: Event): void {
  const input = e.target as HTMLInputElement
  if (input.files?.[0]) void handleFile(input.files[0])
}

function onDrop(e: DragEvent): void {
  e.preventDefault()
  const f = e.dataTransfer?.files?.[0]
  if (f && f.type.startsWith('image/')) void handleFile(f)
}

function onPaste(e: ClipboardEvent): void {
  const item = Array.from(e.clipboardData?.items ?? []).find((i) => i.type.startsWith('image/'))
  const file = item?.getAsFile()
  if (file) void handleFile(file)
}

onMounted(() => window.addEventListener('paste', onPaste))
onBeforeUnmount(() => {
  window.removeEventListener('paste', onPaste)
  stopCamera()
})

async function startCamera(): Promise<void> {
  scanErr.value = ''
  scanResult.value = null
  parsed.value = null
  try {
    stream = await openCamera()
    cameraOn.value = true
    if (videoEl.value) {
      videoEl.value.srcObject = stream
      await videoEl.value.play()
      const tick = async (): Promise<void> => {
        if (!cameraOn.value || !videoEl.value) return
        try {
          const res = await decodeFrame(videoEl.value)
          if (res) {
            scanResult.value = res
            await parseKind(res.text)
            stopCamera()
            return
          }
        } catch {
          // 单帧失败继续下一帧
        }
        rafId = requestAnimationFrame(() => void tick())
      }
      rafId = requestAnimationFrame(() => void tick())
    }
  } catch (e: unknown) {
    scanErr.value = e instanceof Error ? e.message : String(e)
  }
}

function stopCamera(): void {
  cameraOn.value = false
  if (rafId) cancelAnimationFrame(rafId)
  rafId = 0
  stream?.getTracks().forEach((t) => t.stop())
  stream = null
}

function copyScanText(): void {
  const t = scanResult.value?.text
  if (t && navigator.clipboard?.writeText) void navigator.clipboard.writeText(t)
}

function openScanUrl(): void {
  const t = scanResult.value?.text
  if (t && /^https?:\/\//.test(t)) window.open(t, '_blank', 'noopener')
}

const kindLabel = computed(() => {
  const r = parsed.value as { label?: unknown } | null
  return typeof r?.label === 'string' ? r.label : ''
})
const fieldsList = computed(() => {
  const r = parsed.value as { fields?: Record<string, unknown> } | null
  if (!r?.fields || typeof r.fields !== 'object') return [] as Array<[string, string]>
  return Object.entries(r.fields)
    .filter(([, v]) => typeof v === 'string' || typeof v === 'boolean' || typeof v === 'number')
    .map(([k, v]) => [k, String(v)] as [string, string])
})

/* ---- 历史 ---- */
const history = ref<QrHistoryEntry[]>(loadHistory())
watch(section, (s) => {
  // 切到历史区时重读（其他端/其他操作可能已更新）
  if (s === 'history') history.value = loadHistory()
})
function reuse(entry: QrHistoryEntry): void {
  gen.text = entry.text
  section.value = 'gen'
  void runGen()
}
function dropHistory(ts: number): void {
  history.value = removeHistory(ts)
}
function wipeHistory(): void {
  history.value = clearHistory()
}
</script>

<template>
  <div class="lab">
    <nav class="tabs" aria-label="工作台分区">
      <button
        v-for="s in SECTIONS"
        :key="s.id"
        :class="{ active: section === s.id }"
        @click="section = s.id"
      >
        {{ s.label }}
      </button>
    </nav>

    <!-- 生成 -->
    <section v-if="section === 'gen'" class="pane">
      <label class="lbl">内容</label>
      <textarea v-model="gen.text" rows="4" class="ta" aria-label="二维码内容" placeholder="要编码进二维码的文本 / URL / payload" />
      <div class="row">
        <div class="field">
          <label class="lbl">纠错级别</label>
          <select v-model="gen.ecc" class="mini-select">
            <option value="L">L（7%）</option>
            <option value="M">M（15%）</option>
            <option value="Q">Q（25%）</option>
            <option value="H">H（30%，适合加 Logo）</option>
          </select>
        </div>
        <div class="field">
          <label class="lbl">版本（0=自动）</label>
          <Input v-model="gen.version" type="number" :min="0" :max="40" />
        </div>
        <div class="field">
          <label class="lbl">静区（格）</label>
          <Input v-model="gen.margin" type="number" :min="0" :max="8" />
        </div>
      </div>
      <div class="row">
        <div class="field">
          <label class="lbl">前景色</label>
          <input v-model="gen.fg" type="color" class="color" />
        </div>
        <div class="field">
          <label class="lbl">背景色</label>
          <input v-model="gen.bg" type="color" class="color" />
        </div>
        <div class="field">
          <label class="lbl">模块形状</label>
          <select v-model="gen.dotStyle" class="mini-select">
            <option value="square">方形</option>
            <option value="dot">圆点</option>
            <option value="rounded">圆角</option>
          </select>
        </div>
        <div class="field">
          <label class="lbl">定位点样式</label>
          <select v-model="gen.finderStyle" class="mini-select">
            <option value="square">方形</option>
            <option value="circle">圆形</option>
            <option value="rounded">圆角</option>
          </select>
        </div>
        <div class="field">
          <label class="lbl">Logo（内存，不落盘）</label>
          <input type="file" accept="image/*" class="file" @change="onLogoFile" />
          <Button v-if="gen.logo" variant="ghost" @click="clearLogo">移除 Logo</Button>
        </div>
      </div>
      <p v-if="logoRatioWarn" class="warn">Logo 过大可能无法识别，建议缩小 Logo 或使用 H 级纠错</p>
      <div class="actions">
        <Button :disabled="genBusy" @click="runGen">{{ genBusy ? '生成中…' : '生成二维码' }}</Button>
      </div>
      <ErrorPanel v-if="genErr" :message="genErr" />
      <div v-if="genResult" class="preview">
        <QrCanvas
          :key="previewKey"
          :modules="genResult.modules"
          :size="genResult.size"
          :quiet-zone="style.margin"
          :fg="style.fg"
          :bg="style.bg"
          :dot-style="style.dotStyle"
          :finder-style="style.finderStyle"
          :logo="gen.logo || null"
          :logo-ratio="0.22"
        />
        <p class="meta">
          v{{ genResult.version }} · {{ genResult.size }}×{{ genResult.size }} · 纠错
          {{ genResult.ecc }}
        </p>
        <div class="row">
          <div class="field">
            <label class="lbl">导出像素</label>
            <Input v-model="exportPixels" type="number" :min="64" :max="2048" />
          </div>
          <Button variant="ghost" @click="onDownloadPng">下载 PNG</Button>
          <Button variant="ghost" @click="onDownloadSvg">下载 SVG</Button>
          <Button variant="ghost" @click="onCopyPng">复制 PNG</Button>
        </div>
        <p v-if="exportMsg" class="meta">{{ exportMsg }}</p>
      </div>
    </section>

    <!-- 内容模板 -->
    <section v-else-if="section === 'template'" class="pane">
      <label class="lbl">模板类型</label>
      <select v-model="tplId" class="mini-select" aria-label="模板类型">
        <option v-for="t in TEMPLATES" :key="t.id" :value="t.id">{{ t.label }}</option>
      </select>
      <template v-for="f in tpl.fields" :key="f.key">
        <label class="lbl">{{ f.label }}<span v-if="f.required" class="req">*</span></label>
        <textarea
          v-if="f.type === 'textarea'"
          v-model="tplForm[f.key]"
          rows="2"
          class="ta"
          :aria-label="f.label"
          :placeholder="f.placeholder"
        />
        <select v-else-if="f.type === 'select'" v-model="tplForm[f.key]" class="mini-select" :aria-label="f.label">
          <option v-for="o in f.options" :key="o" :value="o">{{ o }}</option>
        </select>
        <Input v-else v-model="tplForm[f.key]" :placeholder="f.placeholder" />
      </template>
      <div class="actions">
        <Button @click="runTemplate">生成 payload 并填充</Button>
      </div>
      <ErrorPanel v-if="tplErr" :message="tplErr" />
      <p v-if="tplPayload" class="meta payload">{{ tplPayload }}</p>
    </section>

    <!-- 批量生成 -->
    <section v-else-if="section === 'batch'" class="pane">
      <label class="lbl">多行内容（每行一条，≤50 条）</label>
      <textarea v-model="batch.text" rows="6" class="ta" aria-label="批量内容" placeholder="第一行内容&#10;第二行内容" />
      <div class="row">
        <div class="field">
          <label class="lbl">纠错级别</label>
          <select v-model="batch.ecc" class="mini-select">
            <option value="L">L</option>
            <option value="M">M</option>
            <option value="Q">Q</option>
            <option value="H">H</option>
          </select>
        </div>
        <div class="field">
          <label class="lbl">导出像素</label>
          <Input v-model="exportPixels" type="number" :min="64" :max="2048" />
        </div>
        <Button :disabled="genBusy" @click="runBatch">批量生成</Button>
      </div>
      <ErrorPanel v-if="batchErr" :message="batchErr" />
      <div v-if="batchItems.length" class="grid">
        <div v-for="(item, i) in batchItems" :key="i" class="cell">
          <QrCanvas :modules="item.modules" :size="item.size" :quiet-zone="style.margin" :fg="style.fg" :bg="style.bg" :dot-style="style.dotStyle" :finder-style="style.finderStyle" />
          <p class="meta" :title="item.text">{{ item.text }}</p>
          <Button variant="ghost" @click="onBatchDownload(item, i)">下载 PNG</Button>
        </div>
      </div>
    </section>

    <!-- 识别 -->
    <section v-else-if="section === 'scan'" class="pane">
      <p class="meta">BarcodeDetector {{ detectorOk ? '可用' : '不可用（将自动使用 jsQR 兜底）' }} · jsQR 按需懒加载</p>
      <div class="drop" @dragover.prevent @drop="onDrop">
        <input type="file" accept="image/*" class="file" @change="onScanFile" />
        <p class="meta">选择 / 拖拽 / 直接粘贴（⌘V）二维码截图</p>
      </div>
      <div class="actions">
        <Button v-if="!cameraOn" @click="startCamera">打开摄像头扫码</Button>
        <Button v-else variant="ghost" @click="stopCamera">停止摄像头</Button>
      </div>
      <video v-show="cameraOn" ref="videoEl" class="video" playsinline muted />
      <ErrorPanel v-if="scanErr" :message="scanErr" />
      <div v-if="scanBusy" class="meta">识别中…</div>
      <div v-if="scanResult" class="scan-result">
        <p class="meta">
          来源：{{ scanResult.source === 'detector' ? 'BarcodeDetector' : 'jsQR' }}
          <template v-if="kindLabel"> · 类型：{{ kindLabel }}</template>
        </p>
        <p class="payload">{{ scanResult.text }}</p>
        <dl v-if="fieldsList.length" class="fields">
          <template v-for="([k, v]) in fieldsList" :key="k">
            <dt>{{ k }}</dt>
            <dd>{{ v }}</dd>
          </template>
        </dl>
        <div class="actions">
          <Button variant="ghost" @click="copyScanText">复制原文</Button>
          <Button v-if="/^https?:\/\//.test(scanResult.text)" variant="ghost" @click="openScanUrl">打开链接</Button>
        </div>
      </div>
    </section>

    <!-- 历史 -->
    <section v-else class="pane">
      <EmptyState v-if="!history.length" title="暂无历史" description="生成二维码后自动记录（≤20 条，仅存本机）" />
      <template v-else>
        <ul class="hist">
          <li v-for="h in history" :key="h.ts">
            <span class="meta">{{ new Date(h.ts).toLocaleString() }} · {{ h.kind }}</span>
            <span class="htext" :title="h.text">{{ h.text }}</span>
            <Button variant="ghost" @click="reuse(h)">复用</Button>
            <Button variant="ghost" @click="dropHistory(h.ts)">删除</Button>
          </li>
        </ul>
        <div class="actions"><Button variant="ghost" @click="wipeHistory">清空历史</Button></div>
      </template>
    </section>
  </div>
</template>

<style scoped>
.mini-select {
  font-size: 12px;
  padding: 4px 6px;
  border: 1px solid var(--border);
  border-radius: var(--radius-sm);
  background: var(--bg-surface);
  color: var(--text);
}
.ta {
  width: 100%;
  padding: var(--space-2);
  border: 1px solid var(--border);
  border-radius: var(--radius-sm);
  background: var(--bg-surface);
  color: var(--text);
  font-size: 12px;
  resize: vertical;
}
.lab { display: flex; flex-direction: column; gap: 12px; }
.tabs { display: flex; gap: 8px; flex-wrap: wrap; }
.tabs button {
  border: 1px solid var(--border);
  background: var(--bg-secondary, transparent);
  border-radius: var(--radius-sm);
  padding: 6px 14px;
  cursor: pointer;
  color: inherit;
}
.tabs button.active { background: var(--accent); color: var(--accent-fg, #fff); border-color: var(--accent); }
.pane { display: flex; flex-direction: column; gap: 10px; }
.lbl { font-size: 12px; opacity: 0.75; }
.req { color: var(--danger, #d33); margin-left: 2px; }
.row { display: flex; gap: 12px; flex-wrap: wrap; align-items: flex-end; }
.field { display: flex; flex-direction: column; gap: 4px; min-width: 140px; }
.color { width: 48px; height: 28px; padding: 0; border: 1px solid var(--border); border-radius: var(--radius-sm); background: none; }
.file { font-size: 12px; }
.actions { display: flex; gap: 8px; flex-wrap: wrap; }
.preview { display: flex; flex-direction: column; gap: 8px; align-items: flex-start; }
.meta { font-size: 12px; opacity: 0.7; margin: 0; }
.warn { color: var(--warning, #b8860b); font-size: 12px; margin: 0; }
.payload { font-family: var(--font-mono, monospace); font-size: 12px; word-break: break-all; background: var(--bg-secondary, #f5f5f5); padding: 8px; border-radius: var(--radius-sm); }
.grid { display: grid; grid-template-columns: repeat(auto-fill, minmax(180px, 1fr)); gap: 12px; }
.cell { display: flex; flex-direction: column; gap: 6px; align-items: center; border: 1px solid var(--border); border-radius: var(--radius-sm); padding: 10px; }
.cell .meta { max-width: 100%; overflow: hidden; text-overflow: ellipsis; white-space: nowrap; }
.drop { border: 1px dashed var(--border); border-radius: var(--radius-sm); padding: 16px; text-align: center; }
.video { width: 100%; max-width: 360px; border-radius: var(--radius-sm); }
.scan-result { display: flex; flex-direction: column; gap: 8px; }
.fields { display: grid; grid-template-columns: auto 1fr; gap: 4px 12px; font-size: 12px; }
.fields dt { opacity: 0.6; }
.fields dd { margin: 0; word-break: break-all; }
.hist { list-style: none; margin: 0; padding: 0; display: flex; flex-direction: column; gap: 6px; }
.hist li { display: flex; gap: 8px; align-items: center; }
.htext { flex: 1; overflow: hidden; text-overflow: ellipsis; white-space: nowrap; font-size: 13px; }
</style>
