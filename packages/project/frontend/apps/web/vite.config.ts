import { defineConfig } from 'vite'
import vue from '@vitejs/plugin-vue'

export default defineConfig({
  plugins: [vue()],
  server: {
    port: 5180,
    host: true,
  },
  // box-bridge 是工作区软链包，直接吃 TS 源码，不做预打包
  optimizeDeps: {
    exclude: ['box-bridge'],
  },
})
