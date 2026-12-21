<script setup lang="ts">
// 图片工坊 P1 · SVG 转 PNG tab（DEV-17）：blob URL → <img> 位图通道（不执行脚本）
import { onBeforeUnmount, ref, shallowRef } from 'vue'
import { Button, ErrorPanel, Input, useToast } from 'box-ui'
import { checkSvg, svgToPng } from '../engine/svg'
import { useMediaContext } from '../../../media/components/context-key'
import { formatMediaError } from '../../../media/core/errors'

const toast = useToast()
const err = ref('')
const busy = ref(false)
const svgText = ref(
  '<svg xmlns="http://www.w3.org/2000/svg" width="128" height="128" viewBox="0 0 128 128">\n  <circle cx="64" cy="64" r="56" fill="#4a90d9"/>\n  <text x="64" y="76" font-size="40" text-anchor="middle" fill="#fff">B</text>\n</svg>',
)
const widthStr = ref('128')
const heightStr = ref('128')
const jpeg = ref(false)

const resultUrl = ref('')
const resultBlob = shallowRef<Blob | null>(null)
const media = useMediaContext()
const urls: string[] = []
onBeforeUnmount(() => {
  urls.forEach((u) => URL.revokeObjectURL(u))
  resultUrl.value = ''
})

function prefill(): void {
  const c = checkSvg(svgText.value)
  if (c.ok && c.width && c.height) {
    widthStr.value = String(c.width)
    heightStr.value = String(c.height)
  }
}

async function convert(): Promise<void> {
  err.value = ''
  busy.value = true
  try {
    const w = Number(widthStr.value) || 0
    const h = Number(heightStr.value) || 0
    const blob = await svgToPng(svgText.value, w, h, jpeg.value ? 'image/jpeg' : 'image/png')
    const url = URL.createObjectURL(blob)
    urls.push(url)
    resultUrl.value = url
    resultBlob.value = blob
    const name = `svg-${Date.now()}.${jpeg.value ? 'jpg' : 'png'}`
    media.emitResults([{ name, blob, note: `${w}×${h}`, toolId: 'media.image.svg' }], true)
    toast.push(`已转换为 ${name}（${w}×${h}）`, 'success')
  } catch (e: unknown) {
    err.value = formatMediaError(e)
  } finally {
    busy.value = false
  }
}

</script>

<template>
  <div class="sv">
    <ErrorPanel v-if="err" tone="danger" title="转换失败" :detail="err" />
    <div class="grid">
      <section class="left">
        <textarea v-model="svgText" class="code" rows="12" spellcheck="false" />
        <div class="ops">
          <Button variant="ghost" @click="prefill">从 SVG 读取尺寸</Button>
        </div>
        <p class="muted">安全口径：经 blob URL 的 &lt;img&gt; 位图通道渲染，内嵌脚本不执行；引用外链资源/字体会加载失败并提示。</p>
      </section>
      <aside class="params">
        <div class="row">
          <Input v-model="widthStr" type="number" label="输出宽 px" />
          <Input v-model="heightStr" type="number" label="输出高 px" />
        </div>
        <label class="inline"><input v-model="jpeg" type="checkbox" /> 输出 JPEG（透明转白底）</label>
        <Button variant="primary" :loading="busy" @click="convert">转换为 {{ jpeg ? 'JPEG' : 'PNG' }}</Button>
        <div v-if="resultUrl" class="result">
          <img :src="resultUrl" alt="SVG 转换结果" />
        </div>
        <p class="muted">字体缺失时文字会回退系统字体；建议 SVG 内嵌字体或转曲。</p>
      </aside>
    </div>
  </div>
</template>

<style scoped>
.sv { display: flex; flex-direction: column; gap: var(--space-3); }
.grid { display: grid; grid-template-columns: 1fr 300px; gap: var(--space-3); align-items: start; }
@media (max-width: 960px) { .grid { grid-template-columns: 1fr; } }
.left { display: flex; flex-direction: column; gap: var(--space-2); }
.code { width: 100%; box-sizing: border-box; font-family: var(--font-mono); font-size: 12px; border: 1px solid var(--border); border-radius: 8px; padding: var(--space-2); background: var(--surface-2); color: var(--text); resize: vertical; }
.ops { display: flex; gap: var(--space-2); }
.params { display: flex; flex-direction: column; gap: var(--space-2); }
.row { display: grid; grid-template-columns: 1fr 1fr; gap: var(--space-2); }
.inline { display: flex; align-items: center; gap: var(--space-2); font-size: 13px; }
.result { display: flex; flex-direction: column; gap: var(--space-2); align-items: flex-start; }
.result img { max-width: 100%; max-height: 300px; background: var(--surface-2); border-radius: 8px; }
.muted { color: var(--text-muted); font-size: 12px; margin: 0; }
</style>
