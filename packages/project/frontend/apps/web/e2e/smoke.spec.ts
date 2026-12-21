// e2e 最小冒烟（DEV-27 G3）：可达 / 可进入 / 可出结果 / 许可可见
// 口径：specs/DEV-27 §2.3——断言保持最小，不做像素级与性能断言（属 #/dev/bench 职责）。
import { expect, test } from '@playwright/test'
import { join } from 'node:path'
import { fileURLToPath } from 'node:url'

const FIXTURE_PNG = join(fileURLToPath(new URL('.', import.meta.url)), '..', '..', '..', '..', 'fixtures', 'media', 'png-4x2-gray.png')

test('首页可达', async ({ page }) => {
  await page.goto('/')
  await expect(page.locator('h1').first()).toBeVisible()
})

test('媒体工作台可进入（新壳）', async ({ page }) => {
  await page.goto('/#/t/media.image.studio?wb=1')
  await expect(page.locator('input[type="file"]').first()).toBeAttached({ timeout: 20_000 })
})

test('图片压缩处理夹具出结果', async ({ page }) => {
  await page.goto('/#/t/media.image.studio?wb=1')
  await page.locator('input[type="file"]').first().setInputFiles(FIXTURE_PNG)
  await page.getByRole('button', { name: '开始处理' }).click()
  // 文件槽状态 chip 由「待处理」流转为「完成」（FileSlot STATUS_LABEL.done）
  await expect(page.locator('.chip').filter({ hasText: '完成' }).first()).toBeVisible({ timeout: 20_000 })
})

test('设置页开源许可可见', async ({ page }) => {
  await page.goto('/#/settings')
  await expect(page.getByRole('heading', { name: '开源许可' })).toBeVisible()
  await expect(page.getByText('mediabunny（MPL-2.0').first()).toBeVisible()
})

// DEV-28：音频信息工具冒烟（程序化 WAV：44 字节头 + 8000 样本 16-bit 单声道 8kHz ≈ 1s）
function makeWavBuffer(): Buffer {
  const samples = 8000
  const buf = Buffer.alloc(44 + samples * 2)
  buf.write('RIFF', 0)
  buf.writeUInt32LE(36 + samples * 2, 4)
  buf.write('WAVE', 8)
  buf.write('fmt ', 12)
  buf.writeUInt32LE(16, 16)
  buf.writeUInt16LE(1, 20) // PCM
  buf.writeUInt16LE(1, 22) // mono
  buf.writeUInt32LE(8000, 24)
  buf.writeUInt32LE(16000, 28)
  buf.writeUInt16LE(2, 32)
  buf.writeUInt16LE(16, 34)
  buf.write('data', 36)
  buf.writeUInt32LE(samples * 2, 40)
  for (let i = 0; i < samples; i++) {
    buf.writeInt16LE(Math.round(Math.sin((i / samples) * Math.PI * 8) * 8000), 44 + i * 2)
  }
  return buf
}

test('音频信息读取 WAV 出元数据表', async ({ page }) => {
  await page.goto('/#/t/media.audio.info?wb=1')
  await page.locator('input[type="file"]').first().setInputFiles({
    name: 'tone.wav',
    mimeType: 'audio/wav',
    buffer: makeWavBuffer(),
  })
  await page.getByRole('button', { name: '读取' }).click()
  await expect(page.locator('.meta th').filter({ hasText: '采样率' }).first()).toBeVisible({ timeout: 20_000 })
})
