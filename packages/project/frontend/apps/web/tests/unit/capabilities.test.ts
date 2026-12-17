import { describe, expect, it } from 'vitest'
import {
  computeModuleBadges,
  getCapabilityState,
  isModuleRunnable,
  registerCapabilityProbe,
  type CapabilityProbe,
} from '../../src/capabilities'
import type { BoxModule } from 'box-bridge'

const mod = (over: Partial<BoxModule>): BoxModule => ({
  id: 'x',
  category: 'devtools',
  title: 'X',
  params: [],
  result: { type: 'string' },
  ...over,
})

describe('capabilities 探测注册表', () => {
  it('未注册探针 → unavailable；注册后覆盖', () => {
    // DEV-10 起 net.dns.resolve 已注册真实探针，这里用真正未注册的名字验证兜底
    expect(getCapabilityState('net.dns.resolve.bogus')).toBe('unavailable')
    const probe: CapabilityProbe = () => 'available'
    registerCapabilityProbe('net.dns.resolve.bogus', probe)
    expect(getCapabilityState('net.dns.resolve.bogus')).toBe('available')
    registerCapabilityProbe('net.dns.resolve.bogus', () => 'limited')
    expect(getCapabilityState('net.dns.resolve.bogus')).toBe('limited')
  })
  it('DEV-10：net.* 探针注册后在线环境 available', () => {
    for (const c of ['net.dns.resolve', 'net.rdap.lookup', 'net.http.request']) {
      expect(getCapabilityState(c)).not.toBe('unavailable')
    }
  })
})

describe('isModuleRunnable', () => {
  it('空 capabilities 可运行', () => {
    expect(isModuleRunnable(mod({}), 'web')).toBe(true)
  })
  it('平台不支持 → 不可运行', () => {
    expect(isModuleRunnable(mod({ platforms: ['desktop'] }), 'web')).toBe(false)
  })
  it('能力 unavailable → 不可运行', () => {
    expect(isModuleRunnable(mod({ capabilities: ['net.tls.inspect'] }), 'web')).toBe(false)
  })
})

describe('computeModuleBadges', () => {
  it('空 capabilities → 离线可用', () => {
    const b = computeModuleBadges(mod({}), 'web')
    expect(b.some((x) => x.text === '离线可用')).toBe(true)
  })
  it('net.http.request + web → 需联网 + 浏览器跨域限制', () => {
    const b = computeModuleBadges(mod({ capabilities: ['net.http.request'] }), 'web').map(
      (x) => x.text,
    )
    expect(b).toContain('需联网')
    expect(b).toContain('浏览器跨域限制')
  })
  it('net.tls.inspect + web → 仅桌面端', () => {
    const b = computeModuleBadges(mod({ capabilities: ['net.tls.inspect'] }), 'web').map(
      (x) => x.text,
    )
    expect(b).toContain('仅桌面端')
  })
  it('platforms 不含当前端 → 当前端不可用', () => {
    const b = computeModuleBadges(mod({ platforms: ['desktop'] }), 'web')
    expect(b[0]).toMatchObject({ text: '当前端不可用', tone: 'danger' })
  })
  it('未知能力名 → 原名展示', () => {
    const b = computeModuleBadges(mod({ capabilities: ['future.cap'] }), 'web')
    expect(b.some((x) => x.text === 'future.cap')).toBe(true)
  })
})
