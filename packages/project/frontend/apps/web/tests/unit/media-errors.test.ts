// media-errors —— 统一错误码归一器单测（DEV-27 G1）
// 口径：specs/DEV-27 §2.2——MediaError 直通 / 关键词映射 / 兜底 INTERNAL；映射表顺序即优先级。
import { describe, expect, it } from 'vitest'
import { createMediaError, formatMediaError, toMediaError } from '../../src/media/core/errors'

describe('toMediaError 直通', () => {
  it('已是 MediaError 形态则原样返回，不重复归一', () => {
    const me = createMediaError('DECODE_FAILED', '原始细节')
    expect(toMediaError(me)).toBe(me)
  })

  it('L1 封装抛出的 MediaError（含 code/advice/retryable）直通', () => {
    const me = { code: 'OUT_OF_MEMORY', message: '内存不足，处理中断', advice: '请换更小的文件或分段处理', retryable: false }
    const out = toMediaError(me)
    expect(out.code).toBe('OUT_OF_MEMORY')
    expect(out.detail).toBeUndefined()
  })
})

describe('toMediaError 关键词映射', () => {
  const cases: Array<[string, string]> = [
    ['该文件没有音轨（纯视频文件无法提取音频）', 'NO_AUDIO_TRACK'],
    ['该文件没有视频轨，无法截帧', 'NO_VIDEO_TRACK'],
    ['当前环境不支持 AAC 编码，可改用 MP3 / WAV 输出', 'NEEDS_REENCODE'],
    ['当前浏览器不支持动图逐帧解码，请换用 Chrome / Edge', 'NEEDS_REENCODE'],
    ['操作已取消', 'CANCELLED'],
    ['文件 1.png 超过单文件上限 300MB', 'INPUT_TOO_LARGE'],
    ['带反同步标志的 ID3 标签暂不支持写回', 'UNSUPPORTED_FORMAT'],
    ['图片解码失败（格式可能不受当前环境支持）', 'DECODE_FAILED'],
    ['无法识别该文件（容器或封装损坏）', 'DECODE_FAILED'],
    ['文件读取失败', 'DECODE_FAILED'],
    ['图片编码失败', 'ENCODE_FAILED'],
    ['M4A 输出为空', 'ENCODE_FAILED'],
    ['切分结果超过 200 段上限，请调大段长或减少段数', 'PARAM_INVALID'],
    ['变速倍率须在 0.25–4 之间', 'PARAM_INVALID'],
    ['目标大小换算出的码率过低，请调大目标体积', 'PARAM_INVALID'],
  ]
  for (const [raw, code] of cases) {
    it(`「${raw.slice(0, 18)}…」→ ${code}`, () => {
      const out = toMediaError(new Error(raw))
      expect(out.code).toBe(code)
      expect(out.detail).toBe(raw)
    })
  }
})

describe('toMediaError 兜底与展示', () => {
  it('无关键词命中回落 INTERNAL 且原 message 进 detail', () => {
    const out = toMediaError(new Error('SVG 渲染失败（可能引用了外链资源或字体）'))
    expect(out.code).toBe('INTERNAL')
    expect(out.detail).toBe('SVG 渲染失败（可能引用了外链资源或字体）')
  })

  it('非 Error 抛出物（字符串）同样归一', () => {
    expect(toMediaError('文件读取失败').code).toBe('DECODE_FAILED')
  })

  it('formatMediaError 输出主文案+建议拼接', () => {
    const s = formatMediaError(new Error('图片编码失败'))
    expect(s).toBe('结果编码失败。请尝试调整输出参数（如降低分辨率/码率）后重试')
  })
})
