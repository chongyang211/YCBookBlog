<script setup lang="ts">
// 设置页（DEV-12 T1，spec §4.1）：外观 / 数据 / 关于
// 数据只存在本机：导出 = 7 个 tb.* key 整包快照；导入 = 按 key 整体覆盖；清除 = 二次确认
import { computed, ref } from 'vue'
import { Button, Modal, ThemeToggle } from 'box-ui'
import { store } from '../store'
import { preference, setPreference } from '../theme'
import {
  DATA_KEYS,
  clearAllData,
  clearKey,
  exportAllData,
  hasSensitiveData,
  importAllData,
  keyCount,
  type DataExport,
} from '../settings/data-keys'
import { fmtBytes } from '../media/core/format'
import { clearMediaResults, useMediaUsage } from '../media/core/resources'

const notice = ref('')
const err = ref('')
const clearOpen = ref(false)
const warnOpen = ref(false)
const fileInput = ref<HTMLInputElement | null>(null)

/* 媒体结果只存在于内存（不落盘）：这里显示占用并可一键清空（DEV-20） */
const mediaUsage = useMediaUsage()

function doClearMediaResults(): void {
  const bytes = mediaUsage.value.bytes
  const n = clearMediaResults()
  notice.value = n ? `已清空 ${n} 个媒体结果，释放 ${fmtBytes(bytes)}` : '当前没有媒体结果'
}

/* localStorage 不是响应式数据源：导入 / 清除后递增版本号，让 counts 重新求值 */
const dataVersion = ref(0)
const counts = computed<Record<string, number>>(() => {
  void dataVersion.value
  const m: Record<string, number> = {}
  for (const k of DATA_KEYS) m[k.key] = keyCount(k.key)
  return m
})

const totalItems = computed(() => Object.values(counts.value).reduce((a, b) => a + b, 0))
const moduleCount = computed(() => store.manifest?.modules.length ?? 0)

function doExport(): void {
  // 含接口集合/环境变量（可能存有令牌/密钥）时先警告
  if (hasSensitiveData()) {
    warnOpen.value = true
    return
  }
  download()
}

function download(): void {
  const blob = new Blob([JSON.stringify(exportAllData(), null, 2)], { type: 'application/json' })
  const a = document.createElement('a')
  a.href = URL.createObjectURL(blob)
  a.download = `baoboxiang-data-${new Date().toISOString().slice(0, 10)}.json`
  a.click()
  URL.revokeObjectURL(a.href)
  notice.value = '已导出到下载目录'
}

async function onImportFile(ev: Event): Promise<void> {
  const file = (ev.target as HTMLInputElement).files?.[0]
  if (!file) return
  err.value = ''
  notice.value = ''
  try {
    const parsed = JSON.parse(await file.text()) as DataExport
    const n = importAllData(parsed)
    dataVersion.value++
    notice.value = `已导入 ${n} 项（按 key 整体覆盖）`
  } catch (e: unknown) {
    err.value = e instanceof Error ? e.message : String(e)
  } finally {
    if (fileInput.value) fileInput.value.value = ''
  }
}

function doClearAll(): void {
  clearAllData()
  dataVersion.value++
  clearOpen.value = false
  notice.value = '已清除全部本机数据'
}

function doClearKey(key: string): void {
  clearKey(key)
  dataVersion.value++
  notice.value = '已清除该项数据'
}
</script>

<template>
  <div class="settings">
    <header class="head">
      <h1>设置</h1>
      <p class="muted">外观与本地数据管理。数据只存在本机：无账号、无云端、无遥测。</p>
    </header>

    <p v-if="notice" class="notice" role="status">{{ notice }}</p>
    <p v-if="err" class="error" role="alert">{{ err }}</p>

    <section class="card" aria-labelledby="s-appearance">
      <h2 id="s-appearance">外观</h2>
      <div class="row">
        <span class="row-label">主题</span>
        <ThemeToggle :model-value="preference" @update:model-value="setPreference" />
        <span class="muted hint">跟随系统 / 浅色 / 深色</span>
      </div>
    </section>

    <section class="card" aria-labelledby="s-data">
      <h2 id="s-data">数据（本机 localStorage，共 {{ totalItems }} 条）</h2>
      <ul class="keys">
        <li v-for="k in DATA_KEYS" :key="k.key" class="key-row">
          <span class="key-label">{{ k.label }}</span>
          <code class="mono">{{ k.key }}</code>
          <span class="muted">{{ counts[k.key] }} 条</span>
          <button
            class="mini-btn"
            type="button"
            :disabled="counts[k.key] === 0"
            @click="doClearKey(k.key)"
          >
            清除
          </button>
        </li>
      </ul>
      <div class="ops">
        <Button variant="secondary" @click="doExport">导出全部</Button>
        <Button variant="secondary" @click="fileInput?.click()">导入</Button>
        <input ref="fileInput" type="file" accept="application/json,.json" hidden @change="onImportFile" />
        <Button variant="danger" :disabled="totalItems === 0" @click="clearOpen = true">清除全部…</Button>
      </div>
      <p class="hint muted">导出文件包含全部本机数据；接口集合与环境变量可能存有令牌/密钥，请妥善保管。导入按 key 整体覆盖本机数据。</p>
    </section>

    <section class="card" aria-labelledby="s-memory">
      <h2 id="s-memory">媒体结果（仅占用内存）</h2>
      <p class="muted">
        图片 / 音频 / 视频工坊的处理结果只保存在当前页面的内存里，不写入磁盘，关闭页面即释放。当前占用
        <strong data-testid="media-usage">{{ fmtBytes(mediaUsage.bytes) }}</strong>（{{ mediaUsage.results }} 个结果）。
      </p>
      <div class="ops">
        <Button variant="secondary" :disabled="mediaUsage.results === 0" @click="doClearMediaResults">清空媒体结果</Button>
      </div>
    </section>

    <section class="card" aria-labelledby="s-about">
      <h2 id="s-about">关于</h2>
      <ul class="about">
        <li>百宝箱 · C++ 核心（wasm）+ Web 前端，本地优先</li>
        <li>当前 {{ moduleCount }} 个模块在线</li>
        <li>隐私：不收集遥测、不上传输入、无账号体系；网络与接口工具仅直连你指定的目标</li>
        <li>主题偏好、集合、历史等全部数据只存在本机浏览器 localStorage，清除浏览器数据会一并丢失</li>
      </ul>
      <h3 class="licenses-h">开源许可</h3>
      <!-- 与 frontend/NOTICE.md 同步（DEV-27）：NOTICE 为单一事实来源，此处呈现运行时依赖摘要 -->
      <ul class="about licenses">
        <li>Vue / Vue Router（MIT）、CodeMirror 6（MIT）、Lucide 风格内联图标（ISC）</li>
        <li>jsQR（Apache-2.0）、fflate（MIT）、gifenc（MIT）</li>
        <li>@breezystack/lamejs（LGPL-3.0，MP3 编码）、mediabunny（MPL-2.0，视频容器读写）</li>
        <li>C++ 核心：nlohmann/json、qrcodegen、tiny-AES-c、yaml-cpp、toml++、pugixml（均为宽松许可，完整清单见仓库 frontend/NOTICE.md）</li>
      </ul>
    </section>

    <!-- 清除全部：二次确认 -->
    <Modal v-model="clearOpen" title="清除全部本机数据？">
      <p>将删除以下 {{ DATA_KEYS.length }} 项共 {{ totalItems }} 条数据，操作不可撤销：</p>
      <ul class="confirm-list">
        <li v-for="k in DATA_KEYS" :key="k.key">{{ k.label }}（{{ counts[k.key] }} 条）</li>
      </ul>
      <div class="modal-ops">
        <Button variant="secondary" @click="clearOpen = false">取消</Button>
        <Button variant="danger" @click="doClearAll">确认清除</Button>
      </div>
    </Modal>

    <!-- 导出敏感警告 -->
    <Modal v-model="warnOpen" title="导出文件包含敏感信息">
      <p>接口集合与环境变量可能存有令牌/密钥（如 Authorization、API Key）。导出文件请妥善保管，不要分享给他人。</p>
      <div class="modal-ops">
        <Button variant="secondary" @click="warnOpen = false">取消</Button>
        <Button variant="primary" @click="warnOpen = false; download()">仍要导出</Button>
      </div>
    </Modal>
  </div>
</template>

<style scoped>
.settings {
  display: flex;
  flex-direction: column;
  gap: var(--space-4);
}
.head h1 {
  margin: 0 0 var(--space-1);
  font-size: 20px;
}
.muted {
  color: var(--text-muted);
  font-size: 13px;
  margin: 0;
}
.notice {
  margin: 0;
  padding: var(--space-2) var(--space-3);
  border: 1px solid var(--border);
  border-radius: var(--radius-sm);
  background: var(--surface-2);
  font-size: 13px;
}
.error {
  margin: 0;
  padding: var(--space-2) var(--space-3);
  border: 1px solid var(--danger);
  border-radius: var(--radius-sm);
  color: var(--danger-text);
  font-size: 13px;
}
.card {
  border: 1px solid var(--border);
  border-radius: var(--radius);
  background: var(--surface);
  padding: var(--space-4);
  display: flex;
  flex-direction: column;
  gap: var(--space-3);
}
.card h2 {
  margin: 0;
  font-size: 15px;
}
.row {
  display: flex;
  align-items: center;
  gap: var(--space-3);
}
.row-label {
  font-size: 14px;
}
.keys {
  list-style: none;
  margin: 0;
  padding: 0;
  display: flex;
  flex-direction: column;
}
.key-row {
  display: flex;
  align-items: center;
  gap: var(--space-3);
  padding: var(--space-2) 0;
  border-bottom: 1px solid var(--border);
  font-size: 13px;
}
.key-row:last-child {
  border-bottom: none;
}
.key-label {
  min-width: 130px;
}
.mono {
  font-family: var(--font-mono);
  font-size: 12px;
  color: var(--text-muted);
}
.ops {
  display: flex;
  gap: var(--space-3);
  flex-wrap: wrap;
}
.hint {
  font-size: 12px;
}
.about {
  margin: 0;
  padding-left: var(--space-4);
  font-size: 13px;
  color: var(--text-muted);
  display: flex;
  flex-direction: column;
  gap: var(--space-1);
}
.licenses-h {
  margin: var(--space-3) 0 var(--space-1);
  font-size: 14px;
}
.licenses {
  font-size: 12px;
}
.confirm-list {
  margin: 0 0 var(--space-3);
  padding-left: var(--space-4);
  font-size: 13px;
}
.modal-ops {
  display: flex;
  justify-content: flex-end;
  gap: var(--space-3);
  margin-top: var(--space-3);
}
.mini-btn {
  font-size: 12px;
  padding: 2px 10px;
  border: 1px solid var(--border);
  border-radius: var(--radius-sm);
  background: var(--surface);
  color: var(--text);
  cursor: pointer;
  margin-left: auto;
}
.mini-btn:disabled {
  opacity: 0.5;
  cursor: not-allowed;
}
.mini-btn:hover:not(:disabled) {
  border-color: var(--danger);
  color: var(--danger-text);
}
</style>
