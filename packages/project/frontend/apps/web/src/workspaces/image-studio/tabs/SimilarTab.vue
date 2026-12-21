<script setup lang="ts">
// 图片工坊 · 相似图片检测（DEV-20）：文件槽内图片两两比 dHash，汉明距离 ≤ 阈值归为一组；可整组打包
import { computed, onBeforeUnmount, ref, shallowRef, watch } from 'vue'
import { Button, ErrorPanel, Slider, StatusBadge, useToast } from 'box-ui'
import { useMediaContext } from '../../../media/components/context-key'
import { fmtBytes } from '../../../media/core/format'
import { formatMediaError } from '../../../media/core/errors'
import { zipFiles } from '../../../media/core/zip'
import { checkSimilarCount, checkThreshold, DEFAULT_THRESHOLD, dhashFromCanvas, groupSimilar, SIMILAR_LIMIT } from '../engine/similar'
import { loadToCanvas } from './common'

const toast = useToast()
const media = useMediaContext()
const err = ref('')
const busy = ref(false)
const progress = ref('')
const threshold = ref(DEFAULT_THRESHOLD)
const groups = shallowRef<number[][] | null>(null)

const files = computed(() => media.files.value.map((f) => f.file))
const urls = new Map<string, string>()
const thumbs = ref<Record<number, string>>({})
onBeforeUnmount(() => {
  for (const u of urls.values()) URL.revokeObjectURL(u)
})

function thumb(i: number): string {
  const f = files.value[i]
  if (!f) return ''
  let u = urls.get(f.name)
  if (!u) {
    u = URL.createObjectURL(f)
    urls.set(f.name, u)
  }
  return u
}

async function run(): Promise<void> {
  const invalid = checkSimilarCount(files.value.length) ?? checkThreshold(threshold.value)
  if (invalid) {
    err.value = invalid
    return
  }
  err.value = ''
  busy.value = true
  try {
    const hashes: bigint[] = []
    for (let i = 0; i < files.value.length; i++) {
      progress.value = `计算指纹 ${i + 1}/${files.value.length}…`
      const { canvas } = await loadToCanvas(files.value[i], 256)
      hashes.push(dhashFromCanvas(canvas))
    }
    const result = groupSimilar(hashes, threshold.value)
    const next: Record<number, string> = {}
    for (const g of result) for (const i of g) next[i] = thumb(i)
    thumbs.value = next
    groups.value = result
    const inGroups = result.reduce((acc, g) => acc + g.length, 0)
    toast.push(result.length ? `发现 ${result.length} 组相似图片，共 ${inGroups} 张` : '没有发现相似图片', result.length ? 'success' : 'neutral')
  } catch (e: unknown) {
    err.value = formatMediaError(e)
  } finally {
    busy.value = false
    progress.value = ''
  }
}

/** 整组打包：组内原图打成一个 zip 进结果区 */
async function zipGroup(g: number[]): Promise<void> {
  try {
    const zipped = await zipFiles(g.map((i) => ({ outName: files.value[i].name, blob: files.value[i] })))
    const blob = new Blob([zipped as unknown as BlobPart], { type: 'application/zip' })
    const outName = `similar-${g[0] + 1}-${g[g.length - 1] + 1}.zip`
    media.emitResults([{ name: outName, blob, note: `${g.length} 张相似图片`, toolId: 'media.image.similar' }])
    toast.push(`已打包 ${outName}，结果在下方结果区`, 'success')
  } catch (e: unknown) {
    err.value = formatMediaError(e)
  }
}

watch(
  files,
  () => {
    err.value = ''
    groups.value = null
  },
)
</script>

<template>
  <div class="sm">
    <ErrorPanel v-if="err" tone="danger" title="检测失败" :detail="err" />
    <div class="params">
      <p class="muted">
        对文件槽里的图片逐张计算感知指纹（dHash），两两距离不超过阈值的归为一组。只做一次性比对，不建立图片库。上限 {{ SIMILAR_LIMIT }} 张。
      </p>
      <p class="muted">文件槽现有 {{ files.length }} 张图片。</p>
      <Slider v-model="threshold" :min="0" :max="64" label="相似阈值（越大越宽松）" />
      <div class="ops">
        <Button variant="primary" :loading="busy" :disabled="files.length < 2" @click="run">开始检测</Button>
      </div>
      <p v-if="progress" class="muted">{{ progress }}</p>
    </div>
    <section v-if="groups" class="result" aria-label="检测结果">
      <p class="muted">
        <StatusBadge :tone="groups.length ? 'warning' : 'success'">{{ groups.length ? `发现 ${groups.length} 组` : '未发现相似图片' }}</StatusBadge>
        阈值 {{ threshold }}，共比较 {{ files.length }} 张。
      </p>
      <article v-for="(g, n) in groups" :key="g[0]" class="group">
        <header class="gh">
          <span>第 {{ n + 1 }} 组 · {{ g.length }} 张</span>
          <Button variant="secondary" @click="zipGroup(g)">整组打包</Button>
        </header>
        <ul class="thumbs">
          <li v-for="i in g" :key="i">
            <img :src="thumbs[i]" :alt="files[i].name" />
            <span class="muted">{{ files[i].name }} · {{ fmtBytes(files[i].size) }}</span>
          </li>
        </ul>
      </article>
    </section>
  </div>
</template>

<style scoped>
.sm { display: flex; flex-direction: column; gap: var(--space-3); max-width: 860px; }
.params { display: flex; flex-direction: column; gap: var(--space-2); }
.ops { display: flex; gap: var(--space-2); flex-wrap: wrap; }
.result { display: flex; flex-direction: column; gap: var(--space-3); }
.group { display: flex; flex-direction: column; gap: var(--space-2); border: 1px solid var(--border); border-radius: 8px; padding: var(--space-2) var(--space-3); }
.gh { display: flex; align-items: center; justify-content: space-between; gap: var(--space-2); font-size: 13px; }
.thumbs { list-style: none; margin: 0; padding: 0; display: grid; grid-template-columns: repeat(auto-fill, minmax(140px, 1fr)); gap: var(--space-2); }
.thumbs li { display: flex; flex-direction: column; gap: 2px; min-width: 0; }
.thumbs img { width: 100%; height: 110px; object-fit: cover; border-radius: 6px; background: var(--surface-2); }
.muted { color: var(--text-muted); font-size: 12px; margin: 0; overflow: hidden; text-overflow: ellipsis; white-space: nowrap; }
</style>
