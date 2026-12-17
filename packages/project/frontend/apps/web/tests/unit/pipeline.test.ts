// codec-lab 流水线纯逻辑测试（不触 wasm / worker）
import { describe, expect, it } from 'vitest'
import {
  MAX_STEPS as MAX_STEPS_VALUE,
  buildCodecRequest,
  methodHasOption,
  newStep,
  runPipeline,
  type CodecStep,
  type StepOutcome,
} from '../../src/workspaces/codec-lab/pipeline'

function fakeExec(
  outputs: Record<string, string>,
  failAt?: string,
): (step: CodecStep, input: string) => Promise<StepOutcome> {
  return async (step, input) => {
    if (failAt && step.method === failAt) {
      return { step, ok: false, text: '', error: `模拟失败（${step.method}）`, usedWorker: false }
    }
    const text = outputs[step.method] ?? `${input}→${step.method}`
    return { step, ok: true, text, error: '', usedWorker: false }
  }
}

describe('buildCodecRequest', () => {
  it('基础字段', () => {
    const s = { ...newStep('base64'), op: 'decode' as const }
    expect(buildCodecRequest(s, 'abc')).toEqual({
      text: 'abc',
      method: 'base64',
      op: 'decode',
    })
  })

  it('base64url 携带 urlsafe/padding，base85 携带 wrapper，unicode 携带 style', () => {
    const u = { ...newStep('base64url') }
    expect(buildCodecRequest(u, 'x')).toMatchObject({ urlsafe: true, padding: true })
    const b = { ...newStep('base85'), wrapper: true }
    expect(buildCodecRequest(b, 'x')).toMatchObject({ wrapper: true })
    const w = { ...newStep('unicode'), style: 'list' as const }
    expect(buildCodecRequest(w, 'x')).toMatchObject({ style: 'list' })
    // 其他方法不带这些选项
    const p = buildCodecRequest(newStep('base32'), 'x')
    expect(p.urlsafe).toBeUndefined()
    expect(p.wrapper).toBeUndefined()
  })
})

describe('methodHasOption', () => {
  it('按方法显隐', () => {
    expect(methodHasOption('base64url', 'urlsafe')).toBe(true)
    expect(methodHasOption('base64', 'urlsafe')).toBe(false)
    expect(methodHasOption('base85', 'wrapper')).toBe(true)
    expect(methodHasOption('unicode', 'style')).toBe(true)
    expect(methodHasOption('rot13', 'style')).toBe(false)
  })
})

describe('runPipeline', () => {
  it('顺序执行，上一步输出作为下一步输入', async () => {
    const steps = [newStep('hex'), newStep('base64')]
    const r = await runPipeline('in', steps, fakeExec({}))
    expect(r.stoppedAt).toBe(2)
    expect(r.final).toBe('in→hex→base64')
  })

  it('失败即停止，记录首个失败步骤索引', async () => {
    const steps = [newStep('base64'), newStep('rot13'), newStep('hex')]
    const r = await runPipeline('in', steps, fakeExec({}, 'rot13'))
    expect(r.stoppedAt).toBe(1)
    expect(r.outcomes).toHaveLength(2)
    expect(r.outcomes[1].ok).toBe(false)
    expect(r.outcomes[1].error).toContain('模拟失败')
    expect(r.final).toBe('')
  })

  it('空流水线直接返回输入', async () => {
    const r = await runPipeline('same', [], fakeExec({}))
    expect(r.stoppedAt).toBe(0)
    expect(r.final).toBe('same')
  })

  it('MAX_STEPS = 10', () => {
    expect(MAX_STEPS_VALUE).toBe(10)
  })
})

describe('newStep', () => {
  it('id 唯一', () => {
    const a = newStep()
    const b = newStep()
    expect(a.id).not.toBe(b.id)
    expect(a.method).toBe('base64')
  })
})
