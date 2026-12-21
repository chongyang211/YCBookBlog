// Playwright 最小 e2e（DEV-27 G3，plan/05 Q6 口径：Chromium 内核最小冒烟）
// 浏览器走系统 Chrome（channel:'chrome'），不下载 Playwright 自带二进制；
// 依赖 dist 产物：先 `npm run build` 再 `npm run e2e`；不进入 vitest/ctest 门禁。
import { defineConfig } from '@playwright/test'

export default defineConfig({
  testDir: './e2e',
  timeout: 60_000,
  retries: 0,
  use: {
    channel: 'chrome',
    baseURL: 'http://localhost:4173',
    viewport: { width: 1280, height: 800 },
  },
  webServer: {
    command: 'npm run preview',
    url: 'http://localhost:4173',
    reuseExistingServer: !process.env.CI,
    timeout: 30_000,
  },
})
