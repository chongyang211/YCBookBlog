// vitest.config.ts —— 纯逻辑单测（node 环境；绑定测试会加载 resources/native 下的 yc_common）
import { defineConfig } from 'vitest/config';
import { resolve } from 'node:path';

export default defineConfig({
  resolve: {
    alias: { '@shared': resolve('src/shared'), '@contract': resolve('../shared-contract/src') },
  },
  test: {
    environment: 'node',
    include: ['src/**/__tests__/**/*.test.ts'],
  },
});
