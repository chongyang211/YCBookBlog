// defineConfig 取自 vitest/config：同时接受 Vite 配置与下面的 test 段
import { defineConfig } from 'vitest/config'
import vue from '@vitejs/plugin-vue'
import { fileURLToPath, URL } from 'node:url'

// Vite 配置：
// - @ 指向 src，三段式目录（ui/service/data）import 更清爽
// - server 允许 LAN 访问，便于真机测试 Media Session
export default defineConfig({
  plugins: [vue()],
  resolve: {
    alias: {
      '@': fileURLToPath(new URL('./src', import.meta.url)),
      '@contract': fileURLToPath(new URL('../shared-contract/src', import.meta.url)),
    },
  },
  server: {
    port: 5173,
    strictPort: false,
  },
  build: {
    target: 'es2022',
    sourcemap: true,
  },
  // Vitest：纯逻辑测试跑在 node 环境（File / Blob 在 Node 20+ 为全局对象）
  test: {
    environment: 'node',
    include: ['src/**/__tests__/**/*.test.ts'],
  },
})
