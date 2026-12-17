import { defineConfig } from 'vite'
import vue from '@vitejs/plugin-vue'

export default defineConfig({
  plugins: [vue()],
  server: {
    port: 5180,
    host: true,
  },
  // box-bridge / box-ui 是工作区软链包，直接吃 TS 源码，不做预打包
  optimizeDeps: {
    exclude: ['box-bridge', 'box-ui'],
  },
  // 供 scripts/check-bundle.mjs 做体积门禁
  build: {
    manifest: true,
  },
  // worker 内动态 import wasm 工厂（code-splitting），必须用 ES 模块格式
  worker: {
    format: 'es',
  },
})
