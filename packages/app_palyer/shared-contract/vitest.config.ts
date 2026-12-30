import { defineConfig } from 'vitest/config';

// 共享包为纯 TS 源码（两端直读），本配置只用于跑包内自测。
// 本包不独立安装 node_modules：测试经 web/electron 任一端的既有 vitest 运行，
// node_modules 以符号链接指向 ../mini-player-web/node_modules（见 scripts 说明/README）。
export default defineConfig({
  test: {
    environment: 'node',
    include: ['src/__tests__/**/*.test.ts'],
  },
});
