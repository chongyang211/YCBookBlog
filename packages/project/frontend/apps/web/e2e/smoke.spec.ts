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

// DEV-30：安全工作台冒烟。口令信封样例取自 CryptoJS 4.x：
//   CryptoJS.DES / TripleDES / RC4.encrypt('hello 世界', 'secret').toString()
// 淘汰算法应显示「不安全」标注；SM4 raw 密文与 `openssl enc -sm4-cbc` 对拍得到；哈希工具算法下拉含 SM3
const CRYPTOJS_SAMPLES: ReadonlyArray<{ algo: string; label: string; envelope: string }> = [
  { algo: 'des', label: 'DES', envelope: 'U2FsdGVkX19vqQ3iH3Y2LWKlmtn6ro/HwLWf89bQaGg=' },
  { algo: '3des', label: '3DES', envelope: 'U2FsdGVkX1+Lob/vq82rXnky0JNZHqUNX7Q70sAEjyQ=' },
  { algo: 'rc4', label: 'RC4', envelope: 'U2FsdGVkX1+thP7/D1BWYqYRleQv6v5pKZ/bng==' },
]

for (const sample of CRYPTOJS_SAMPLES) {
  test(`安全工作台解开 CryptoJS 生成的 ${sample.label} 数据`, async ({ page }) => {
    await page.goto('/#/t/security.aes')
    await expect(page.getByText('对称加解密', { exact: true }).first()).toBeVisible({ timeout: 20_000 })
    const selects = page.locator('.section select.mini-select')
    await selects.nth(0).selectOption(sample.algo)
    await page.locator('.section textarea').first().fill(sample.envelope)
    await page.locator('.section input').first().fill('secret')
    await selects.nth(1).selectOption('decrypt')
    await expect(page.getByText('不安全，仅用于兼容历史数据')).toBeVisible()
    await page.getByRole('button', { name: '执行' }).click()
    await expect(page.locator('.section pre.result').first()).toHaveText('hello 世界', { timeout: 20_000 })
  })
}

test('安全工作台 SM4 raw 加密结果与 OpenSSL 一致', async ({ page }) => {
  await page.goto('/#/t/security.aes')
  await expect(page.getByText('对称加解密', { exact: true }).first()).toBeVisible({ timeout: 20_000 })
  const selects = page.locator('.section select.mini-select')
  await selects.nth(0).selectOption('sm4')
  await expect(selects.nth(2)).toHaveValue('openssl') // SM4 的口令信封格式名默认为 openssl
  await selects.nth(2).selectOption('raw')
  await page.locator('.section textarea').first().fill('hello 世界')
  const key = '0123456789abcdeffedcba9876543210'
  await page.locator('.section input').nth(0).fill(key)
  await page.locator('.section input').nth(1).fill(key)
  await expect(page.getByText('不安全，仅用于兼容历史数据')).toHaveCount(0) // SM4 不带淘汰标注
  await page.getByRole('button', { name: '执行' }).click()
  await expect(page.locator('.section pre.result').first()).toHaveText('0a0808d3258481183079c69bfdd5b9f4', { timeout: 20_000 })
})

test('哈希工具算法下拉含 SM3', async ({ page }) => {
  await page.goto('/#/t/devtools.hash')
  await expect(page.locator('select').first().locator('option[value="sm3"]')).toHaveCount(1)
})
