<script setup lang="ts">
// 图片工坊：StudioShell（左侧分组导航 + 文件槽 + 结果区）+ 内联批量工具面板
// 内联工具（压缩/转换/调整/EXIF 清除/信息/Base64）沿用 DEV-13 批量口径：顺序批量、单项失败隔离、可取消
// 独立工具（滤镜/水印/图标/拼图/切图/取色/SVG）在 tools.ts 注册并懒加载（DEV-19）
import { computed, onBeforeUnmount, ref, shallowRef, watch } from 'vue'
import { useRoute, useRouter } from 'vue-router'
import type { BoxModule } from 'box-bridge'
import { Button, EmptyState, ErrorPanel, Input, Select, Slider, Switch, useToast } from 'box-ui'
import { getBox } from '../box/loader'
import StudioShell from '../media/components/StudioShell.vue'
import MediaWorkbench from '../media/components/workbench/MediaWorkbench.vue'
import BeforeAfterStage from '../media/components/workbench/BeforeAfterStage.vue'
import { applyWorkbenchQuery, useWorkbenchFlag } from '../media/core/workbench-flag'
import { createMediaContext, type MediaFileItem } from '../media/core/context'
import { fmtBytes } from '../media/core/format'
import { resolveTool } from '../media/core/registry'
import { registerMediaContext, trackObjectUrl } from '../media/core/resources'
import { usePresetBridge } from '../media/core/preset-bridge'
import { defaultAdjust, fileToDataUrl, inspectImage, runImageBatch } from './image-studio/engine/image'
import { probeImageCaps } from './image-studio/engine/capabilities'
import type { ImageCaps, ImageMeta, ImageResultItem } from './image-studio/engine/types'
import { IMAGE_DEFAULT_TOOL, IMAGE_SLOT_LABELS, IMAGE_STUDIO_ID, imageTools } from './image-studio/tools'
import CropOverlay from './image-studio/CropOverlay.vue'
import { formatMediaError } from '../media/core/errors'

const props = defineProps<{ module: BoxModule }>()
const router = useRouter()
const route = useRoute()
const toast = useToast()

/* ---- 新旧壳切换（DEV-23）：?wb=1 一次性写入，之后由开关/localStorage 决定 ---- */
applyWorkbenchQuery(route.query as Record<string, unknown>)
const wb = useWorkbenchFlag()
const shell = computed(() => (wb.value ? MediaWorkbench : StudioShell))

function toastOk(text: string): void {
  toast.push(text, 'success')
}
function toastErr(text: string): void {
  toast.push(text, 'danger')
}

/* ---- 统一文件上下文（文件槽 + 结果区） ---- */
const ctx = createMediaContext({
  accept: (f) => f.type.startsWith('image/'),
  rejectMessage: '请选择图片文件（PNG / JPEG / WebP / GIF / BMP 等）',
})
const files = ctx.files

/* ---- 当前工具（深链 /t/<id>；入口卡回落默认工具） ---- */
const tool = computed(() => resolveTool(imageTools, props.module.id, IMAGE_DEFAULT_TOOL))
const isInline = computed(() => !tool.value.load)
/** 内联工具短名：compress / convert / resize / exif / info / base64 */
const k = computed(() => tool.value.id.replace('media.image.', ''))

function navigate(id: string): void {
  void router.replace(`/t/${id === IMAGE_STUDIO_ID ? IMAGE_DEFAULT_TOOL : id}`)
}

const busy = ref(false)
const progress = ref('')
const err = ref('')
const caps = shallowRef<ImageCaps | null>(null)

// 参数（各工具独立；数值输入走字符串态，运行时转换）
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

// info / exif 读取结果（仅当前文件）
const meta = shallowRef<ImageMeta | null>(null)
const metaBusy = ref(false)

// base64
const b64Text = ref('')
const b64Mime = ref('')
const b64Reverse = ref('')
const b64ReverseUrl = ref('')

// 预览
const previewUrl = ref('')
const urlsToRevoke: string[] = []

// 对比（DEV-23 起压缩试点，DEV-24 泛化到全部产出图片的内联工具）：
// 最新结果属于当前工具时，提供「后」图 URL
const compareAfterUrl = ref('')
watch(
  [() => ctx.results.value[0], tool],
  ([r, t]) => {
    compareAfterUrl.value = r && t && r.toolId === t.id ? makeUrl(r.blob) : ''
  },
  { immediate: true },
)
const comparable = computed(() => ['compress', 'convert', 'resize', 'exif'].includes(k.value))

function makeUrl(blob: Blob): string {
  return trackObjectUrl(URL.createObjectURL(blob))
}

const unregisterCtx = registerMediaContext(ctx)
onBeforeUnmount(() => {
  urlsToRevoke.forEach((u) => URL.revokeObjectURL(u))
  unregisterCtx()
})

/* ---- 预设：内联工具的参数读写器（DEV-20；字段 = 表单态键） ---- */
usePresetBridge(
  ctx,
  computed(() => tool.value.id),
  () =>
    k.value === 'compress'
      ? { quality: quality.value, format: compressFormat.value }
      : k.value === 'convert'
        ? { format: convertFormat.value }
        : {},
  (p) => {
    if (k.value === 'compress') {
      if (p.quality !== undefined) quality.value = Number(p.quality) || 80
      if (p.format) compressFormat.value = String(p.format)
    } else if (k.value === 'convert') {
      if (p.format) convertFormat.value = String(p.format)
    }
  },
)

void probeImageCaps().then((c) => (caps.value = c))

/* ---- 当前文件变化：重置读取态并预览 ---- */
watch(
  ctx.current,
  (file) => {
    meta.value = null
    b64Text.value = ''
    previewUrl.value = ''
    if (file) void fileToDataUrl(file).then((u) => (previewUrl.value = u))
  },
  { immediate: true },
)

function clearAll(): void {
  ctx.clearFiles()
  meta.value = null
  b64Text.value = ''
}

const totalSaving = computed(() => {
  const items = files.value.filter((f) => f.status === 'done' && f.result)
  return items.reduce((acc, f) => {
    const r = f.result as ImageResultItem
    return acc + (r.inputBytes - r.outputBytes)
  }, 0)
})

const runLabel = computed(() =>
  k.value === 'info' || k.value === 'base64' ? '读取' : k.value === 'exif' ? '清除元数据并导出' : '开始处理',
)

/* ---- 运行当前内联工具的处理 ---- */
let aborter: AbortController | null = null

/** 当前内联工具的 op 与参数（run 与 retry 共用，DEV-24） */
function opAndParams(): { op: 'compress' | 'convert' | 'adjust' | 'clearExif'; params: Record<string, unknown> } {
  const op = k.value === 'exif' ? 'clearExif' : k.value === 'resize' ? 'adjust' : k.value
  const params =
    k.value === 'compress'
      ? { compress: { quality: quality.value, format: compressFormat.value } }
      : k.value === 'convert'
        ? { convert: { format: convertFormat.value } }
        : { adjust: adjustParams() }
  return { op: op as 'compress' | 'convert' | 'adjust' | 'clearExif', params }
}

async function run(): Promise<void> {
  if (busy.value || !files.value.length || !isInline.value) return
  if (k.value === 'info' || k.value === 'base64') {
    await readFirst()
    return
  }
  err.value = ''
  busy.value = true
  aborter = new AbortController()
  const list: MediaFileItem[] = files.value.map((f) => ({ ...f, status: 'pending' as const, result: undefined }))
  files.value = list
  const { op, params } = opAndParams()
  try {
    await runImageBatch(op, list.map((f) => f.file), params, {
      signal: aborter.signal,
      onItemStart: (i, total, name) => {
        progress.value = `处理中 ${i + 1}/${total}：${name}`
        list[i] && (list[i].status = 'running')
        files.value = [...list]
      },
      onItemDone: (i, item) => {
        list[i] = { ...list[i], status: 'done', result: item }
        files.value = [...list]
        ctx.emitResults([
          { name: item.outName, blob: item.blob, note: `${fmtBytes(item.inputBytes)} → ${fmtBytes(item.outputBytes)}`, toolId: tool.value.id },
        ])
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
    if (saved > 0 && (k.value === 'compress' || k.value === 'convert' || k.value === 'exif')) toastOk(`共节省 ${fmtBytes(saved)}`)
  } finally {
    busy.value = false
    aborter = null
  }
}

function cancel(): void {
  aborter?.abort()
  files.value = files.value.map((f) => (f.status === 'pending' || f.status === 'running' ? { ...f, status: 'cancelled' } : f))
}

/* ---- 队列重试（DEV-24）：仅重跑单个失败/取消项，成功项不动 ---- */
async function retryItem(index: number): Promise<void> {
  if (busy.value || !isInline.value) return
  const item = files.value[index]
  if (!item || (item.status !== 'failed' && item.status !== 'cancelled')) return
  err.value = ''
  busy.value = true
  aborter = new AbortController()
  const { op, params } = opAndParams()
  const patch = (status: MediaFileItem['status'], extra?: Partial<MediaFileItem>): void => {
    files.value = files.value.map((f, i) => (i === index ? { ...f, status, ...extra } : f))
  }
  try {
    await runImageBatch(op, [item.file], params, {
      signal: aborter.signal,
      onItemStart: () => patch('running'),
      onItemDone: (_i, r) => {
        patch('done', { result: r, message: undefined })
        ctx.emitResults([
          { name: r.outName, blob: r.blob, note: `${fmtBytes(r.inputBytes)} → ${fmtBytes(r.outputBytes)}`, toolId: tool.value.id },
        ])
      },
      onItemError: (_i, _name, message) => patch('failed', { message }),
    })
    progress.value = `重试完成：${item.file.name}`
  } finally {
    busy.value = false
    aborter = null
  }
}

/* ---- info / exif：读当前文件 ---- */
async function readFirst(): Promise<void> {
  const first = ctx.current.value ?? files.value[0]?.file
  if (!first) return
  err.value = ''
  metaBusy.value = true
  meta.value = null
  try {
    const box = await getBox()
    meta.value = await inspectImage((id, req) => box.invoke(id, req), first)
    if (k.value === 'base64') {
      b64Text.value = await fileToDataUrl(first)
      b64Mime.value = first.type
    }
  } catch (e: unknown) {
    err.value = formatMediaError(e)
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
    ctx.emitResults([{ name: 'decoded', blob: blob, toolId: tool.value.id }])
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
  const push = (key: string, v: unknown) => v !== undefined && (rows.push([key, String(v)]), 1)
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
  <component :is="shell"
    :tools="imageTools"
    :slot-labels="IMAGE_SLOT_LABELS"
    :context="ctx"
    :module-id="module.id"
    :default-tool-id="IMAGE_DEFAULT_TOOL"
    accept="image/*"
    :reject-message="ctx.rejectMessage"
    :progress="progress"
    zip-name="image-studio.zip"
    paste
    :caption="caps ? `本地处理 · 不上传 ｜ 可编码：${caps.encode.map((m) => m.replace('image/', '')).join(' / ')}` : '本地处理 · 不上传'"
    @navigate="navigate"
    @cancel="cancel"
    :queue-retryable="true"
    @queue-retry="retryItem"
  >
    <template #stage>
        <!-- 预览 -->
        <section class="preview">
          <BeforeAfterStage
            v-if="comparable && previewUrl && compareAfterUrl"
            :before-src="previewUrl"
            :after-src="compareAfterUrl"
            before-label="原图"
            after-label="处理后"
          />
          <template v-else>
            <img v-if="previewUrl" :src="previewUrl" alt="原图预览" class="origin" />
            <EmptyState v-else title="尚未选择图片" hint="拖入图片或点击上方选择文件，支持批量。" />
          </template>
          <p v-if="totalSaving > 0" class="saving">体积变化：共节省 {{ fmtBytes(totalSaving) }}</p>
        </section>
    </template>

    <template #params>
        <!-- 参数 -->
        <aside class="params">
          <ErrorPanel v-if="err" tone="danger" title="处理失败" :detail="err" />
          <div class="run">
            <Button variant="primary" :loading="busy" :disabled="!files.length" @click="run">{{ runLabel }}</Button>
            <Button v-if="busy" variant="danger" @click="cancel">取消</Button>
            <Button variant="ghost" :disabled="!files.length" @click="clearAll">清空</Button>
          </div>

          <!-- 压缩 -->
          <div v-if="k === 'compress'" class="panel">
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
          <div v-else-if="k === 'convert'" class="panel">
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
          <div v-else-if="k === 'resize'" class="panel">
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
              <p v-else class="muted">先在上方选择图片，再在预览图上框选裁剪区域。</p>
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
          <div v-else-if="k === 'exif'" class="panel">
            <template v-if="metaBusy">读取中…</template>
            <template v-else-if="meta && meta.ok">
              <p v-if="hasGps" class="gps">⚠ 检测到 GPS 位置信息（含经纬度），建议清除后再分享。</p>
              <table class="meta">
                <tbody>
                  <tr v-for="[key, v] in metaRows(meta)" :key="key">
                    <th>{{ key }}</th>
                    <td>{{ v }}</td>
                  </tr>
                </tbody>
              </table>
              <p v-if="!metaRows(meta).length" class="muted">该图片不含可读元数据。</p>
              <p class="muted">「清除元数据并导出」会把文件槽中的图片按原格式重编码，剥离 EXIF/GPS（方向已应用）。</p>
            </template>
            <p v-else class="muted">选择图片后点「读取」查看 EXIF。</p>
          </div>

          <!-- 信息 -->
          <div v-else-if="k === 'info'" class="panel">
            <template v-if="metaBusy">读取中…</template>
            <template v-else-if="meta && meta.ok">
              <table class="meta">
                <tbody>
                  <tr v-for="[key, v] in metaRows(meta)" :key="key">
                    <th>{{ key }}</th>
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
              <p class="muted">{{ b64Mime }} ｜ Data URL {{ fmtBytes(b64Text.length) }}（Base64 比原字节膨胀约 33%）</p>
              <textarea class="b64" readonly :value="b64Text" @focus="($event.target as HTMLTextAreaElement).select()" />
              <Button variant="secondary" @click="copyB64">复制 Data URL</Button>
            </template>
            <p v-else class="muted">选择图片后点「读取」生成 Base64。</p>
            <hr />
            <p class="panel-title">Data URL → 图片</p>
            <Input v-model="b64Reverse" type="text" label="粘贴 data:image/…;base64," placeholder="data:image/png;base64,…" />
            <Button variant="secondary" :disabled="!b64Reverse" @click="applyB64Reverse">解析预览</Button>
            <div v-if="b64ReverseUrl" class="reverse">
              <img :src="b64ReverseUrl" alt="Data URL 解析预览" />
              <Button variant="ghost" @click="downloadReverse">生成结果</Button>
            </div>
          </div>
        </aside>
    </template>
  </component>
</template>

<style scoped>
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
  max-height: 460px;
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
.run,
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
.muted {
  color: var(--text-muted);
  font-size: 12px;
  margin: 0;
}
</style>
