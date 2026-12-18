<script setup lang="ts">
// 图片工坊（DEV-13 批次一）：压缩 / 转换 / 调整 / EXIF / 信息 / Base64
// DEV-17 P1：滤镜 / 水印 / 图标 / 更多（拼图·切图·取色·SVG）——独立子组件懒加载
// 本地处理不上传；顺序批量、单项失败隔离、可取消
import { computed, defineAsyncComponent, onBeforeUnmount, ref, shallowRef, watch } from 'vue'
import { Button, EmptyState, ErrorPanel, Input, Select, Slider, StatusBadge, Switch, useToast } from 'box-ui'
import { getBox } from '../box/loader'
import { downloadBlob } from './qr-studio/export'
import { downloadZip, zipFiles } from './image-studio/export-zip'
import { defaultAdjust, fileToDataUrl, inspectImage, runImageBatch } from './image-studio/engine/image'
import { probeImageCaps } from './image-studio/engine/capabilities'
import type { ImageCaps, ImageMeta, ImageResultItem } from './image-studio/engine/types'
import CropOverlay from './image-studio/CropOverlay.vue'

const FilterTab = defineAsyncComponent(() => import('./image-studio/tabs/FilterTab.vue'))
const WatermarkTab = defineAsyncComponent(() => import('./image-studio/tabs/WatermarkTab.vue'))
const FaviconTab = defineAsyncComponent(() => import('./image-studio/tabs/FaviconTab.vue'))
const MoreTab = defineAsyncComponent(() => import('./image-studio/tabs/MoreTab.vue'))

const toast = useToast()

function toastOk(text: string): void {
  toast.push(text, 'success')
}
function toastErr(text: string): void {
  toast.push(text, 'danger')
}

type Tab = 'compress' | 'convert' | 'adjust' | 'exif' | 'info' | 'base64' | 'filter' | 'watermark' | 'favicon' | 'more'
const TABS: Array<{ value: Tab; label: string }> = [
  { value: 'compress', label: '压缩' },
  { value: 'convert', label: '转换' },
  { value: 'adjust', label: '调整' },
  { value: 'filter', label: '滤镜' },
  { value: 'watermark', label: '水印' },
  { value: 'favicon', label: '图标' },
  { value: 'more', label: '更多' },
  { value: 'exif', label: 'EXIF' },
  { value: 'info', label: '信息' },
  { value: 'base64', label: 'Base64' },
]

/** DEV-17 P1 tab：整块交给独立子组件（交互模型与批量队列不同） */
const isP1Tab = computed(() => tab.value === 'filter' || tab.value === 'watermark' || tab.value === 'favicon' || tab.value === 'more')

interface QueueItem {
  file: File
  status: 'pending' | 'running' | 'done' | 'failed' | 'cancelled'
  message?: string
  result?: ImageResultItem
}

const files = shallowRef<QueueItem[]>([])
const tab = ref<Tab>('compress')
const busy = ref(false)
const progress = ref('')
const err = ref('')
const caps = shallowRef<ImageCaps | null>(null)

// 参数（各 tab 独立；数值输入走字符串态，运行时转换）
const quality = ref(80)
const compressFormat = ref('auto')
const convertFormat = ref('image/png')
const adjust = ref(defaultAdjust())
const longEdgeStr = ref('1920')
const widthStr = ref('1920')
const heightStr = ref('1080')
const rotateStr = ref('0')

// 自由裁剪与比例裁切互斥：选比例或清除时丢弃 cropRect，仅 custom 保留
watch(
  () => adjust.value.cropRatio,
  (v) => {
    if (v !== 'custom') adjust.value.cropRect = null
  },
)

function resetCrop(): void {
  adjust.value.cropRect = null
}

function adjustParams(): typeof adjust.value {
  return {
    ...adjust.value,
    longEdge: Number(longEdgeStr.value) || 0,
    width: Number(widthStr.value) || 0,
    height: Number(heightStr.value) || 0,
    rotate: (Number(rotateStr.value) || 0) as 0 | 90 | 180 | 270,
  }
}

// info / exif 读取结果（仅第一个文件）
const meta = shallowRef<ImageMeta | null>(null)
const metaBusy = ref(false)

// base64
const b64Text = ref('')
const b64Mime = ref('')
const b64Reverse = ref('')
const b64ReverseUrl = ref('')

// 预览
const previewUrl = ref('')
const resultUrl = ref('')
const urlsToRevoke: string[] = []

function makeUrl(blob: Blob): string {
  const u = URL.createObjectURL(blob)
  urlsToRevoke.push(u)
  return u
}

onBeforeUnmount(() => urlsToRevoke.forEach((u) => URL.revokeObjectURL(u)))

void probeImageCaps().then((c) => (caps.value = c))

function addFiles(list: FileList | File[]): void {
  const imgs = Array.from(list).filter((f) => f.type.startsWith('image/'))
  if (!imgs.length) {
    toastErr('请选择图片文件（PNG / JPEG / WebP / GIF / BMP 等）')
    return
  }
  files.value = [
    ...files.value,
    ...imgs.map((file) => ({ file, status: 'pending' as const })),
  ]
  showPreview(imgs[0])
}

function showPreview(file: File): void {
  meta.value = null
  void fileToDataUrl(file).then((u) => {
    previewUrl.value = u
  })
}

function onPick(e: Event): void {
  const input = e.target as HTMLInputElement
  if (input.files?.length) addFiles(input.files)
  input.value = ''
}

function onDrop(e: DragEvent): void {
  e.preventDefault()
  if (e.dataTransfer?.files.length) addFiles(e.dataTransfer.files)
}

function removeItem(index: number): void {
  files.value = files.value.filter((_, i) => i !== index)
}

function clearAll(): void {
  files.value = []
  resultUrl.value = ''
  meta.value = null
  b64Text.value = ''
}

const totalSaving = computed(() => {
  const items = files.value.filter((f) => f.status === 'done' && f.result)
  return items.reduce((acc, f) => acc + (f.result!.inputBytes - f.result!.outputBytes), 0)
})

function fmtSize(n: number): string {
  if (n >= 1024 * 1024) return `${(n / 1024 / 1024).toFixed(1)} MB`
  if (n >= 1024) return `${(n / 1024).toFixed(1)} KB`
  return `${n} B`
}

/* ---- 运行当前 tab 的处理 ---- */
let aborter: AbortController | null = null

async function run(): Promise<void> {
  if (busy.value || !files.value.length) return
  if (tab.value === 'info' || tab.value === 'base64') {
    await readFirst()
    return
  }
  err.value = ''
  busy.value = true
  aborter = new AbortController()
  const list: QueueItem[] = files.value.map((f) => ({ ...f, status: 'pending' as const }))
  files.value = list
  const op = tab.value === 'exif' ? 'clearExif' : (tab.value as 'compress' | 'convert' | 'adjust')
  const params =
    tab.value === 'compress'
      ? { compress: { quality: quality.value, format: compressFormat.value } }
      : tab.value === 'convert'
        ? { convert: { format: convertFormat.value } }
        : { adjust: adjustParams() }
  try {
    await runImageBatch(op === 'clearExif' ? 'clearExif' : op, list.map((f) => f.file), params, {
      signal: aborter.signal,
      onItemStart: (i, total, name) => {
        progress.value = `处理中 ${i + 1}/${total}：${name}`
        list[i] && (list[i].status = 'running')
        files.value = [...list]
      },
      onItemDone: (i, item) => {
        list[i] = { ...list[i], status: 'done', result: item }
        files.value = [...list]
        resultUrl.value = makeUrl(item.blob)
      },
      onItemError: (i, _name, message) => {
        list[i] = { ...list[i], status: 'failed', message }
        files.value = [...list]
      },
    })
    const failed = list.filter((f) => f.status === 'failed').length
    progress.value = list.some((f) => f.status === 'pending')
      ? '已取消'
      : `完成：成功 ${list.length - failed}${failed ? `，失败 ${failed}` : ''}`
    const saved = totalSaving.value
    if (saved > 0 && (tab.value === 'compress' || tab.value === 'convert' || tab.value === 'exif'))
      toastOk(`共节省 ${fmtSize(saved)}`)
  } finally {
    busy.value = false
    aborter = null
  }
}

function cancel(): void {
  aborter?.abort()
  files.value = files.value.map((f) =>
    f.status === 'pending' || f.status === 'running' ? { ...f, status: 'cancelled' } : f,
  )
}

function downloadAll(): void {
  const items = files.value.filter((f) => f.result)
  if (!items.length) return
  // 浏览器可能拦截连续多下载：逐个触发，间隔 200ms
  items.forEach((f, i) => setTimeout(() => downloadBlob(f.result!.blob, f.result!.outName), i * 200))
}

const zipping = ref(false)

async function zipAll(): Promise<void> {
  const items = files.value.filter((f) => f.result).map((f) => f.result!)
  if (!items.length) return
  err.value = ''
  zipping.value = true
  try {
    const data = await zipFiles(items)
    downloadZip(data)
    toastOk(`已打包 ${items.length} 个文件`)
  } catch (e: unknown) {
    err.value = `打包失败：${e instanceof Error ? e.message : String(e)}`
  } finally {
    zipping.value = false
  }
}

/* ---- info / exif：读第一个文件 ---- */
async function readFirst(): Promise<void> {
  const first = files.value[0]
  if (!first) return
  err.value = ''
  metaBusy.value = true
  meta.value = null
  try {
    const box = await getBox()
    meta.value = await inspectImage((id, req) => box.invoke(id, req), first.file)
    if (tab.value === 'base64') {
      b64Text.value = await fileToDataUrl(first.file)
      b64Mime.value = first.file.type
    }
  } catch (e: unknown) {
    err.value = e instanceof Error ? e.message : String(e)
  } finally {
    metaBusy.value = false
  }
}

async function copyB64(): Promise<void> {
  if (!b64Text.value) return
  try {
    await navigator.clipboard.writeText(b64Text.value)
    toastOk('已复制 Data URL')
  } catch {
    toastErr('复制失败，请手动选择文本')
  }
}

async function downloadReverse(): Promise<void> {
  if (!b64ReverseUrl.value) return
  try {
    const blob = await (await fetch(b64ReverseUrl.value)).blob()
    downloadBlob(blob, 'decoded')
  } catch {
    toastErr('下载失败')
  }
}

async function applyB64Reverse(): Promise<void> {
  const text = b64Reverse.value.trim()
  if (!text) return
  err.value = ''
  if (!/^data:image\/[a-z+.-]+;base64,/i.test(text)) {
    err.value = '请粘贴以 data:image/…;base64, 开头的 Data URL'
    return
  }
  try {
    const res = await fetch(text)
    const blob = await res.blob()
    b64ReverseUrl.value = makeUrl(blob)
  } catch {
    err.value = 'Data URL 解析失败'
  }
}

function metaRows(m: ImageMeta): Array<[string, string]> {
  const rows: Array<[string, string]> = []
  const push = (k: string, v: unknown) => v !== undefined && (rows.push([k, String(v)]), 1)
  push('格式', m.format)
  push('MIME', m.mime)
  push('宽高', m.width ? `${m.width} × ${m.height}` : undefined)
  push('位深', m.bit_depth)
  push('透明通道', m.has_alpha ? '有' : undefined)
  if (m.animated) push('动画帧数', m.frames)
  push('渐进式', m.progressive ? '是' : undefined)
  push('EXIF 方向', m.orientation)
  push('ICC 配置', m.icc_present ? '有' : undefined)
  const ex = m.exif
  if (ex) {
    push('相机', [ex.make, ex.model].filter(Boolean).join(' ') || undefined)
    push('拍摄时间', ex.date_time_original ?? ex.date_time)
    push('曝光', ex.exposure ? `${ex.exposure}s` : undefined)
    push('光圈', ex.f_number ? `f/${ex.f_number}` : undefined)
    push('ISO', ex.iso)
    push('焦距', ex.focal_length ? `${ex.focal_length}mm` : undefined)
  }
  return rows
}

const hasGps = computed(() => Boolean(meta.value?.exif?.gps?.present))
</script>

<template>
  <div class="studio" @dragover.prevent @drop="onDrop">
    <header class="head">
      <div class="ops">
        <button
          v-for="t in TABS"
          :key="t.value"
          class="op"
          :class="{ active: tab === t.value }"
          type="button"
          @click="tab = t.value"
        >
          {{ t.label }}
        </button>
      </div>
      <span v-if="caps" class="caps muted">
        本地处理 · 不上传 ｜ 可编码：{{ caps.encode.map((m) => m.replace('image/', '')).join(' / ') }}
      </span>
    </header>

    <!-- DEV-17 P1 tab：独立子组件整块渲染 -->
    <template v-if="isP1Tab">
      <FilterTab v-if="tab === 'filter'" />
      <WatermarkTab v-else-if="tab === 'watermark'" />
      <FaviconTab v-else-if="tab === 'favicon'" />
      <MoreTab v-else />
    </template>

    <div v-else class="body">
      <!-- 左：文件队列 -->
      <aside class="queue">
        <label class="drop">
          <input type="file" accept="image/*" multiple hidden @change="onPick" />
          拖入图片，或点击选择（可多选）
        </label>
        <ul v-if="files.length" class="list">
          <li v-for="(f, i) in files" :key="f.file.name + i" class="item">
            <span class="name" :title="f.file.name">{{ f.file.name }}</span>
            <StatusBadge
              :tone="f.status === 'done' ? 'success' : f.status === 'failed' ? 'danger' : f.status === 'running' ? 'info' : 'neutral'"
            >
              {{ f.status === 'pending' ? '待处理' : f.status === 'running' ? '处理中' : f.status === 'done' ? '完成' : f.status === 'failed' ? '失败' : '已取消' }}
            </StatusBadge>
            <button class="x" type="button" title="移除" @click="removeItem(i)">×</button>
            <span v-if="f.message" class="msg">{{ f.message }}</span>
          </li>
        </ul>
        <p v-if="progress" class="muted">{{ progress }}</p>
        <div class="queue-ops">
          <Button variant="primary" :loading="busy" :disabled="!files.length" @click="run">
            {{ tab === 'info' || tab === 'base64' ? '读取' : tab === 'exif' ? '清除元数据并导出' : '开始处理' }}
          </Button>
          <Button v-if="busy" variant="danger" @click="cancel">取消</Button>
          <Button variant="secondary" :disabled="!files.some((f) => f.result)" @click="downloadAll">
            下载结果
          </Button>
          <Button
            variant="secondary"
            :loading="zipping"
            :disabled="zipping || !files.some((f) => f.result)"
            @click="zipAll"
          >
            打包 zip
          </Button>
          <Button variant="ghost" :disabled="!files.length" @click="clearAll">清空</Button>
        </div>
      </aside>

      <!-- 中：预览 -->
      <section class="preview">
        <div v-if="resultUrl" class="result-preview">
          <figure>
            <img :src="resultUrl" alt="处理结果预览" />
            <figcaption class="muted">处理结果预览</figcaption>
          </figure>
        </div>
        <img v-else-if="previewUrl" :src="previewUrl" alt="原图预览" class="origin" />
        <EmptyState v-else title="尚未选择图片" hint="拖入图片或点击左侧选择文件，支持批量。" />
        <p v-if="totalSaving > 0" class="saving">
          体积变化：共节省 {{ fmtSize(totalSaving) }}
        </p>
      </section>

      <!-- 右：参数 -->
      <aside class="params">
        <ErrorPanel v-if="err" tone="danger" title="处理失败" :detail="err" />

        <!-- 压缩 -->
        <div v-if="tab === 'compress'" class="panel">
          <Slider v-model="quality" :min="1" :max="100" label="质量" hint="JPEG / WebP 生效" />
          <Select
            v-model="compressFormat"
            label="输出格式"
            :options="[
              { value: 'auto', label: '自动（PNG 保持 PNG，其余 WebP）' },
              { value: 'image/jpeg', label: 'JPEG（透明转白底）' },
              { value: 'image/webp', label: 'WebP' },
              { value: 'image/png', label: 'PNG（无损，无质量参数）' },
            ]"
          />
        </div>

        <!-- 转换 -->
        <div v-else-if="tab === 'convert'" class="panel">
          <Select
            v-model="convertFormat"
            label="目标格式"
            :options="[
              { value: 'image/png', label: 'PNG' },
              { value: 'image/jpeg', label: 'JPEG（透明转白底）' },
              { value: 'image/webp', label: 'WebP' },
            ]"
          />
          <p class="muted">AVIF / JPEG XL 编码需 WASM 编解码器（批次二接入），当前走 Canvas 快路径。</p>
        </div>

        <!-- 调整 -->
        <div v-else-if="tab === 'adjust'" class="panel">
          <Select
            v-model="adjust.resizeMode"
            label="缩放"
            :options="[
              { value: 'none', label: '保持原尺寸' },
              { value: 'percent', label: '按百分比' },
              { value: 'longEdge', label: '限制长边' },
              { value: 'custom', label: '自定义宽高' },
            ]"
          />
          <Slider v-if="adjust.resizeMode === 'percent'" v-model="adjust.percent" :min="1" :max="400" label="百分比 %" />
          <Input v-if="adjust.resizeMode === 'longEdge'" v-model="longEdgeStr" type="number" label="长边（像素）" />
          <div v-if="adjust.resizeMode === 'custom'" class="row">
            <Input v-model="widthStr" type="number" label="宽" />
            <Input v-model="heightStr" type="number" label="高" />
          </div>
          <label v-if="adjust.resizeMode !== 'none'" class="inline">
            <Switch v-model="adjust.allowUpscale" /> 允许放大
          </label>
          <Select
            v-model="adjust.cropRatio"
            label="裁切"
            :options="[
              { value: '', label: '不裁切' },
              { value: '1:1', label: '1:1（居中裁切）' },
              { value: '4:3', label: '4:3（居中裁切）' },
              { value: '16:9', label: '16:9（居中裁切）' },
              { value: '3:4', label: '3:4（居中裁切）' },
              { value: '9:16', label: '9:16（居中裁切）' },
              { value: 'custom', label: '自由裁剪（图上框选）' },
            ]"
          />
          <template v-if="adjust.cropRatio === 'custom'">
            <CropOverlay v-if="previewUrl" v-model="adjust.cropRect" :src="previewUrl" />
            <p v-else class="muted">先在左侧选择图片，再在预览图上框选裁剪区域。</p>
            <label class="inline">
              <Button variant="ghost" :disabled="!adjust.cropRect" @click="resetCrop">清除裁剪框</Button>
            </label>
          </template>
          <Select
            v-model="rotateStr"
            label="旋转"
            :options="[
              { value: '0', label: '0°' },
              { value: '90', label: '90°' },
              { value: '180', label: '180°' },
              { value: '270', label: '270°' },
            ]"
          />
          <label class="inline"><Switch v-model="adjust.flipH" /> 水平翻转</label>
          <label class="inline"><Switch v-model="adjust.flipV" /> 垂直翻转</label>
        </div>

        <!-- EXIF -->
        <div v-else-if="tab === 'exif'" class="panel">
          <template v-if="metaBusy">读取中…</template>
          <template v-else-if="meta && meta.ok">
            <p v-if="hasGps" class="gps">⚠ 检测到 GPS 位置信息（含经纬度），建议清除后再分享。</p>
            <table class="meta">
              <tbody>
                <tr v-for="[k, v] in metaRows(meta)" :key="k">
                  <th>{{ k }}</th>
                  <td>{{ v }}</td>
                </tr>
              </tbody>
            </table>
            <p v-if="!metaRows(meta).length" class="muted">该图片不含可读元数据。</p>
            <p class="muted">「清除元数据并导出」会把选中图片按原格式重编码，剥离 EXIF/GPS（方向已应用）。</p>
          </template>
          <p v-else class="muted">选择图片后点「读取」查看 EXIF。</p>
        </div>

        <!-- 信息 -->
        <div v-else-if="tab === 'info'" class="panel">
          <template v-if="metaBusy">读取中…</template>
          <template v-else-if="meta && meta.ok">
            <table class="meta">
              <tbody>
                <tr v-for="[k, v] in metaRows(meta)" :key="k">
                  <th>{{ k }}</th>
                  <td>{{ v }}</td>
                </tr>
              </tbody>
            </table>
          </template>
          <p v-else-if="meta" class="muted">{{ meta.error }}</p>
          <p v-else class="muted">选择图片后点「读取」查看信息。</p>
        </div>

        <!-- Base64 -->
        <div v-else class="panel">
          <template v-if="b64Text">
            <p class="muted">{{ b64Mime }} ｜ Data URL {{ fmtSize(b64Text.length) }}（Base64 比原字节膨胀约 33%）</p>
            <textarea class="b64" readonly :value="b64Text" @focus="($event.target as HTMLTextAreaElement).select()" />
            <Button variant="secondary" @click="copyB64">复制 Data URL</Button>
          </template>
          <p v-else class="muted">选择图片后点「读取」生成 Base64。</p>
          <hr />
          <p class="panel-title">Data URL → 图片</p>
          <Input
            v-model="b64Reverse"
            type="text"
            label="粘贴 data:image/…;base64,"
            placeholder="data:image/png;base64,…"
          />
          <Button variant="secondary" :disabled="!b64Reverse" @click="applyB64Reverse">解析预览</Button>
          <div v-if="b64ReverseUrl" class="reverse">
            <img :src="b64ReverseUrl" alt="Data URL 解析预览" />
            <Button variant="ghost" @click="downloadReverse">下载</Button>
          </div>
        </div>
      </aside>
    </div>
  </div>
</template>

<style scoped>
.studio {
  display: flex;
  flex-direction: column;
  gap: var(--space-3);
}
.head {
  display: flex;
  align-items: center;
  justify-content: space-between;
  flex-wrap: wrap;
  gap: var(--space-2);
}
.ops {
  display: flex;
  gap: var(--space-1);
  flex-wrap: wrap;
}
.op {
  border: 1px solid var(--border);
  background: transparent;
  color: var(--text);
  border-radius: var(--radius-sm, 6px);
  padding: 4px 12px;
  cursor: pointer;
  font-size: 13px;
}
.op.active {
  background: var(--accent);
  color: var(--accent-fg);
  border-color: var(--accent);
}
.muted {
  color: var(--text-muted);
  font-size: 12px;
  margin: 0;
}
.body {
  display: grid;
  grid-template-columns: 260px 1fr 300px;
  gap: var(--space-3);
  align-items: start;
}
@media (max-width: 960px) {
  .body {
    grid-template-columns: 1fr;
  }
}
.queue {
  display: flex;
  flex-direction: column;
  gap: var(--space-2);
}
.drop {
  border: 1.5px dashed var(--border);
  border-radius: var(--radius-sm, 8px);
  padding: var(--space-3);
  text-align: center;
  cursor: pointer;
  font-size: 13px;
  color: var(--text-muted);
}
.drop:hover {
  border-color: var(--accent);
  color: var(--text);
}
.list {
  list-style: none;
  margin: 0;
  padding: 0;
  display: flex;
  flex-direction: column;
  gap: 4px;
  max-height: 280px;
  overflow: auto;
}
.item {
  display: flex;
  align-items: center;
  gap: var(--space-2);
  font-size: 12px;
}
.name {
  flex: 1;
  overflow: hidden;
  text-overflow: ellipsis;
  white-space: nowrap;
}
.x {
  border: none;
  background: transparent;
  color: var(--text-muted);
  cursor: pointer;
  font-size: 14px;
}
.msg {
  width: 100%;
  color: var(--danger-text);
  font-size: 11px;
}
.queue-ops {
  display: flex;
  flex-wrap: wrap;
  gap: var(--space-2);
}
.preview {
  display: flex;
  flex-direction: column;
  align-items: center;
  gap: var(--space-2);
  min-height: 240px;
  background: var(--surface-2);
  border-radius: var(--radius-sm, 8px);
  padding: var(--space-3);
}
.preview img {
  max-width: 100%;
  max-height: 420px;
  object-fit: contain;
}
.saving {
  color: var(--success-text);
  font-size: 12px;
  margin: 0;
}
.params {
  display: flex;
  flex-direction: column;
  gap: var(--space-2);
}
.panel {
  display: flex;
  flex-direction: column;
  gap: var(--space-2);
}
.panel-title {
  font-weight: 600;
  font-size: 13px;
  margin: 0;
}
.row {
  display: grid;
  grid-template-columns: 1fr 1fr;
  gap: var(--space-2);
}
.inline {
  display: flex;
  align-items: center;
  gap: var(--space-2);
  font-size: 13px;
}
.gps {
  color: var(--danger-text);
  font-size: 12px;
  font-weight: 600;
  margin: 0;
}
.meta {
  width: 100%;
  font-size: 12px;
  border-collapse: collapse;
}
.meta th {
  text-align: left;
  color: var(--text-muted);
  font-weight: 500;
  padding: 2px 8px 2px 0;
  white-space: nowrap;
}
.meta td {
  padding: 2px 0;
  word-break: break-all;
}
.b64 {
  width: 100%;
  height: 120px;
  font-family: var(--font-mono);
  font-size: 11px;
  border: 1px solid var(--border);
  border-radius: var(--radius-sm, 6px);
  padding: var(--space-2);
  background: var(--surface-2);
  color: var(--text);
  resize: vertical;
}
hr {
  border: none;
  border-top: 1px solid var(--border);
  width: 100%;
}
.reverse {
  display: flex;
  flex-direction: column;
  gap: var(--space-2);
  align-items: flex-start;
}
.reverse img {
  max-width: 100%;
  max-height: 200px;
}
</style>
