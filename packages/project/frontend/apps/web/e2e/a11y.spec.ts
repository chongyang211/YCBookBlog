// e2e 可访问性自动扫描（DEV-29：a11y-audit 建议项 2 落地）
// 口径：axe-core 扫描关键页；断言 critical=0（阻塞级），serious 及以下记录到测试输出供 a11y-audit.md 留档复核，不阻塞。
import { expect, test } from '@playwright/test'
import AxeBuilder from '@axe-core/playwright'

async function scan(page: import('@playwright/test').Page, url: string, label: string): Promise<void> {
  await page.goto(url)
  await page.waitForTimeout(1500)
  const results = await new AxeBuilder({ page }).analyze()
  const critical = results.violations.filter((v) => v.impact === 'critical')
  const serious = results.violations.filter((v) => v.impact === 'serious')
  if (serious.length) {
    console.log(`[a11y][${label}] serious 违规（登记 a11y-audit.md 复核）：`)
    for (const v of serious) console.log(`  - ${v.id}: ${v.nodes.length} 处，例：${v.nodes[0]?.target.join(' ')}`)
  }
  expect(critical, `${label} 无 critical 级违规`).toEqual([])
}

test('首页 axe 扫描', async ({ page }) => {
  await scan(page, '/#/', '首页')
})

test('设置页 axe 扫描', async ({ page }) => {
  await scan(page, '/#/settings', '设置页')
})

test('媒体工作台（新壳）axe 扫描', async ({ page }) => {
  await scan(page, '/#/t/media.image.studio?wb=1', '媒体工作台')
})

test('安全工作台 axe 扫描', async ({ page }) => {
  // DEV-30：对称区新增算法下拉与「不安全」标注；工作台为懒加载，等面板渲染后再扫
  await page.goto('/#/t/security.aes')
  await expect(page.getByText('对称加解密', { exact: true }).first()).toBeVisible({ timeout: 20_000 })
  await page.waitForTimeout(1500)
  const results = await new AxeBuilder({ page }).analyze()
  const critical = results.violations.filter((v) => v.impact === 'critical')
  const serious = results.violations.filter((v) => v.impact === 'serious')
  if (serious.length) {
    console.log('[a11y][安全工作台] serious 违规（登记 a11y-audit.md 复核）：')
    for (const v of serious) console.log(`  - ${v.id}: ${v.nodes.length} 处，例：${v.nodes[0]?.target.join(' ')}`)
  }
  expect(critical, '安全工作台 无 critical 级违规').toEqual([])
})
