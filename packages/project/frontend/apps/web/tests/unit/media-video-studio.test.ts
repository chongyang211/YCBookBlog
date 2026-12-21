// 视频工坊批二单测（DEV-16）：宿主模块注册 / hostInvoke 引导 / 历史 store / 探针 / 示例守卫 / 提取升级回归
import { beforeEach, describe, expect, it } from 'vitest'
import type { BoxManifest } from 'box-bridge'
import { registerHostModules } from 'box-bridge'
import { videoModules, audioModules, hostInvoke } from '../../src/host/registry'
import { clearHistory, pushHistory, readHistory } from '../../src/workspaces/video-studio/store'
import { canRecordSampleVideo } from '../../src/workspaces/video-studio/examples'

// 顺序 = 视频工具注册表顺序（DEV-19）；mute 自本 spec 起补隐藏条目，可被命令面板搜到
const VIDEO_IDS = [
  'media.video.convert',
  'media.video.mute',
  'media.video.compress',
  'media.video.merge',
  'media.video.crop',
  'media.video.resize',
  'media.video.watermark',
  'media.video.frame',
  'media.video.gif',
  'media.video.thumbnails',
  'media.video.trim',
  'media.video.speed',
  'media.video.split',
  'media.video.info',
]

beforeEach(() => {
  localStorage.clear()
  clearHistory()
})

describe('video 宿主模块与探针', () => {
  it('视频宿主模块 manifest 注册：工坊入口卡 + 14 个隐藏工具（video-studio 路由；DEV-19/28 注册表驱动）', () => {
    const manifest = { categories: [], modules: [] } as unknown as BoxManifest
    const merged = registerHostModules(manifest, videoModules)
    expect(merged.modules.length).toBe(15)
    expect(merged.modules.map((m) => m.id)).toEqual(['media.video.studio', ...VIDEO_IDS])
    for (const m of merged.modules) {
      expect(m.impl).toBe('host')
      expect(m.ui?.workspace).toBe('video-studio')
      expect(m.category).toBe('media')
    }
    for (const m of merged.modules.filter((x) => x.id !== 'media.video.studio')) {
      expect(m.ui?.hidden).toBe(true)
      expect(m.capabilities).toContain('media.video')
    }
  })

  it('hostInvoke 视频模块全部引导到视频工坊（卡片表单无法承载文件）', async () => {
    for (const id of VIDEO_IDS) {
      await expect(hostInvoke(id, {})).rejects.toThrow('视频工坊')
    }
  })

  it('音频模块清单：工坊入口卡 + 十一条工具（DEV-14 五条 + DEV-17 五条 + DEV-19/28）', () => {
    expect(audioModules.length).toBe(12)
    const extract = audioModules.find((m) => m.id === 'media.audio.extract')
    expect(extract?.subtitle).toContain('M4A')
  })

  it('media.video 探针：jsdom 有 Blob/File → available', async () => {
    const { getCapabilityState } = await import('../../src/capabilities')
    expect(getCapabilityState('media.video')).toBe('available')
  })
})

describe('video-studio 历史 store', () => {
  it('写入/读取/上限 20 条/仅元信息', () => {
    for (let i = 0; i < 25; i++) {
      pushHistory(`clip-${i}.mp4`, 'convert', 1000 + i, 500 + i, 'remux')
    }
    const list = readHistory()
    expect(list.length).toBe(20)
    // ts 单调递增（同毫秒防碰撞）
    for (let i = 1; i < list.length; i++) {
      expect(list[i - 1]!.ts).toBeGreaterThanOrEqual(list[i]!.ts)
    }
    // 只存元信息，无 blob/内容字段
    const item = list[0] as Record<string, unknown>
    for (const key of Object.keys(item)) {
      expect(['ts', 'name', 'op', 'inputBytes', 'outputBytes', 'mode']).toContain(key)
    }
  })

  it('clearHistory 清空', () => {
    pushHistory('a.mp4', 'trim', 1, 1, 'remux')
    expect(readHistory().length).toBe(1)
    clearHistory()
    expect(readHistory().length).toBe(0)
  })
})

describe('示例视频守卫', () => {
  it('jsdom 无 MediaRecorder → 不可录制（UI 隐藏示例按钮）', () => {
    expect(canRecordSampleVideo()).toBe(false)
  })
})
