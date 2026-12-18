// store —— 极简全局状态：wasm 就绪标志 + manifest 快照
// 后续（M2）再引入持久化（最近使用/收藏/设置），M1 保持零依赖
import { reactive } from 'vue'
import { registerHostModules, type BoxManifest } from 'box-bridge'
import { getBox } from './box/loader'
import { hostModules, mediaModules, audioModules, videoModules } from './host/registry'

export const store = reactive({
  ready: false,
  error: '',
  manifest: null as BoxManifest | null,
})

getBox()
  .then((box) => {
    store.manifest = registerHostModules(box.list(), [...hostModules, ...mediaModules, ...audioModules, ...videoModules])
    store.ready = true
  })
  .catch((e: unknown) => {
    store.error = e instanceof Error ? e.message : String(e)
  })
