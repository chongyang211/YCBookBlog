<script setup lang="ts">
// video-studio/tabs/MoreTab —— 更多：雪碧图 / 分段切割（DEV-18 G6/G7 收纳）
// 雪碧图：数量抽帧 + 网格布局 + 可选时间戳叠加 + 单图或逐帧 zip（≤100 帧、单边 ≤8192）
// 分段切割：段数/段长等分，默认极速（关键帧重封装、起点对齐提示），精确可选，≤20 段，失败隔离，zip
import { computed, onBeforeUnmount, ref, shallowRef } from 'vue'
import { Button, ErrorPanel, Input, Select, Slider, Switch, useToast } from 'box-ui'
import { downloadBlob } from '../../qr-studio/export'
import { downloadZip, zipFiles } from '../../image-studio/export-zip'
import { probeVideoFile } from '../engine/probe'
import { runSpritesheetOp, SPRITESHEET_MAX_FRAMES } from '../engine/spritesheet'
import { runSplitOp, SPLIT_MAX_SEGMENTS } from '../engine/segments'
import { fmtDuration, type VideoFileMeta, type VideoResultItem } from '../engine/types'
import { firstVideoFile, fmtBytes } from './common'

const toast = useToast()

const file = shallowRef<File | null>(null)
const meta = shallowRef<VideoFileMeta | null>(null)
const url = ref('')
const busy = ref(false)
const progress = ref('')
const err = ref('')

let urlToRevoke = ''
onBeforeUnmount(() => {
  if (urlToRevoke) URL.revokeObjectURL(urlToRevoke)
})

function onPick(e: Event): void {
  const input = e.target as HTMLInputElement
  const f = input.files?.length ? firstVideoFile(input.files) : null
  input.value = ''
  void load(f)
}

function onDrop(e: DragEvent): void {
  e.preventDefault()
  void load(e.dataTransfer?.files.length ? firstVideoFile(e.dataTransfer.files) : null)
}

async function load(f: File | null): Promise<void> {
  if (!f) return
  err.value = ''
  if (urlToRevoke) URL.revokeObjectURL(urlToRevoke)
  file.value = f
  meta.value = null
  splitResults.value = []
  try {
    meta.value = await probeVideoFile(f, f.name)
    urlToRevoke = URL.createObjectURL(f)
    url.value = urlToRevoke
  } catch (e: unknown) {
    err.value = e instanceof Error ? e.message : String(e)
  }
}

/* ---- 雪碧图 ---- */
const spCount = ref(12)
const spColsStr = ref('0')
const spFormat = ref<'png' | 'jpeg' | 'webp'>('jpeg')
const spQuality = ref(85)
const spLabels = ref(false)
const spZip = ref(false)

async function runSpritesheet(): Promise<void> {
  if (!file.value || busy.value) return
  err.value = ''
  busy.value = true
  try {
    const res = await runSpritesheetOp(file.value, {
      start: 0,
      end: meta.value?.durationSec ?? 0,
      count: spCount.value,
      cols: Number(spColsStr.value) || 0,
      format: spFormat.value,
      jpegQuality: spQuality.value,
      labelTimestamps: spLabels.value,
      perFrame: spZip.value,
    }, {
      onProgress: (frac, text) => (progress.value = `${text} ${Math.round(frac * 100)}%`),
    })
    const dot = file.value.name.lastIndexOf('.')
    const base = dot > 0 ? file.value.name.slice(0, dot) : file.value.name
    const ext = spFormat.value === 'jpeg' ? 'jpg' : spFormat.value
    downloadBlob(res.blob, `${base}-sheet.${ext}`)
    if (res.frames?.length) {
      const zip = await zipFiles(res.frames.map((f) => ({ outName: f.name, blob: f.blob })))
      downloadZip(zip, `${base}-frames.zip`)
    }
    toast.push(`雪碧图完成：${res.count} 帧 · ${res.width}×${res.height} · ${fmtBytes(res.blob.size)}`, 'success')
  } catch (e: unknown) {
    err.value = e instanceof Error ? e.message : String(e)
  } finally {
    busy.value = false
    progress.value = ''
  }
}

/* ---- 分段切割 ---- */
const splitBasis = ref<'count' | 'seconds'>('count')
const splitValueStr = ref('4')
const splitPrecise = ref(false)
const splitResults = shallowRef<VideoResultItem[]>([])
const splitRunId = ref(0)

const splitHint = computed(() => {
  const d = meta.value?.durationSec
  if (d == null || !(d > 0)) return ''
  const value = Number(splitValueStr.value) || 0
  if (splitBasis.value === 'count') return `${Math.min(SPLIT_MAX_SEGMENTS, Math.max(2, Math.floor(value)))} 段，每段约 ${(d / Math.min(SPLIT_MAX_SEGMENTS, Math.max(2, Math.floor(value)))).toFixed(1)}s`
  return `段长 ${value}s，约 ${Math.ceil(d / value)} 段（≤${SPLIT_MAX_SEGMENTS} 段）`
})

async function runSplit(): Promise<void> {
  if (!file.value || !meta.value?.durationSec || busy.value) return
  err.value = ''
  busy.value = true
  const runId = ++splitRunId.value
  try {
    const results = await runSplitOp(file.value, {
      basis: splitBasis.value,
      value: Number(splitValueStr.value) || 0,
      precise: splitPrecise.value,
    }, meta.value.durationSec, {
      onProgress: (frac, text) => (progress.value = `${text} ${Math.round(frac * 100)}%`),
    })
    if (runId === splitRunId.value) splitResults.value = results
    const aligned = results.filter((r) => r.actualStart !== undefined).length
    toast.push(`分段完成：${results.length} 段${aligned ? `（${aligned} 段入点已对齐关键帧）` : ''}`, 'success')
  } catch (e: unknown) {
    err.value = e instanceof Error ? e.message : String(e)
  } finally {
    if (runId === splitRunId.value) {
      busy.value = false
      progress.value = ''
    }
  }
}

async function zipSplit(): Promise<void> {
  if (!splitResults.value.length) return
  try {
    const zip = await zipFiles(splitResults.value.map((r) => ({ outName: r.outName, blob: r.blob })))
    downloadZip(zip, 'video-split.zip')
    toast.push(`已打包 ${splitResults.value.length} 段`, 'success')
  } catch (e: unknown) {
    err.value = e instanceof Error ? e.message : String(e)
  }
}
</script>

<template>
  <div class="tab" @dragover.prevent @drop="onDrop">
    <p class="hint">雪碧图与分段切割。雪碧图 ≤{{ SPRITESHEET_MAX_FRAMES }} 帧、单边 ≤8192px；分段默认极速（关键帧重封装，起点对齐到关键帧），≤{{ SPLIT_MAX_SEGMENTS }} 段。</p>
    <ErrorPanel v-if="err" tone="danger" title="处理失败" :detail="err" />

    <label class="drop">
      <input type="file" accept="video/*" hidden @change="onPick" />
      {{ file ? file.name : '拖入视频，或点击选择（单文件）' }}
    </label>

    <div v-if="file && meta" class="grid wide">
      <section class="left">
        <video :src="url" class="player" controls preload="metadata" />
        <p class="muted">{{ meta.container }} · {{ meta.width }}×{{ meta.height }}<template v-if="meta.durationSec != null"> · {{ fmtDuration(meta.durationSec) }}</template> · {{ fmtBytes(meta.sizeBytes) }}</p>
      </section>
      <section class="right">
        <p class="section-title">缩略图雪碧图</p>
        <Slider v-model="spCount" :min="2" :max="SPRITESHEET_MAX_FRAMES" :step="1" label="帧数" />
        <div class="row2">
          <Input v-model="spColsStr" type="number" label="列数（0=自动）" />
          <Select
            v-model="spFormat"
            label="格式"
            :options="[
              { value: 'jpeg', label: 'JPEG' },
              { value: 'webp', label: 'WebP' },
              { value: 'png', label: 'PNG' },
            ]"
          />
        </div>
        <Slider v-if="spFormat === 'jpeg'" v-model="spQuality" :min="1" :max="100" :step="1" label="JPEG 质量" />
        <label class="inline"><Switch v-model="spLabels" /> 叠加时间戳（mm:ss）</label>
        <label class="inline"><Switch v-model="spZip" /> 同时导出逐帧 PNG（zip）</label>
        <Button variant="primary" :loading="busy" :disabled="!file || busy" @click="runSpritesheet">生成雪碧图</Button>

        <p class="section-title">分段切割</p>
        <Select
          v-model="splitBasis"
          label="切分方式"
          :options="[
            { value: 'count', label: '按段数等分' },
            { value: 'seconds', label: '按段长切分' },
          ]"
        />
        <Input v-model="splitValueStr" type="number" :label="splitBasis === 'count' ? '段数' : '段长（秒）'" />
        <p class="muted">{{ splitHint }}</p>
        <label class="inline"><Switch v-model="splitPrecise" /> 精确模式（重编码，帧级准确；默认极速重封装）</label>
        <p v-if="progress" class="muted">{{ progress }}</p>
        <Button variant="primary" :loading="busy" :disabled="!file || busy || !meta?.durationSec" @click="runSplit">开始切割</Button>
        <ul v-if="splitResults.length" class="res-list">
          <li v-for="r in splitResults" :key="r.outName" class="res">
            <span class="name" :title="r.outName">{{ r.outName }}</span>
            <span class="muted">{{ fmtDuration(r.durationSec) }} · {{ fmtBytes(r.outputBytes) }}<template v-if="r.actualStart !== undefined"> · 入点 {{ r.actualStart.toFixed(2) }}s</template></span>
            <Button variant="ghost" @click="downloadBlob(r.blob, r.outName)">下载</Button>
          </li>
        </ul>
        <Button v-if="splitResults.length > 1" variant="secondary" @click="zipSplit">打包 zip</Button>
      </section>
    </div>
  </div>
</template>

<style scoped src="./tab.css"></style>
