// codec-lab 流水线（DEV-8 F2/G7）：多步有序编码转换，CyberChef 轻量形态
// 本文件为纯逻辑（执行函数注入，可测）；UI 在 CodecLab.vue。
import { invokeInWorker, needsWorker } from '../../workers/client'
import { getBox } from '../../box/loader'

export const CODEC_MODULE = 'devtools.codec'

export const CODEC_METHODS = [
  'base64',
  'base64url',
  'base32',
  'base58',
  'base85',
  'url',
  'hex',
  'html_entity',
  'unicode',
  'ascii',
  'rot13',
] as const

export type CodecMethod = (typeof CODEC_METHODS)[number]

export const MAX_STEPS = 10

export interface CodecStep {
  id: string
  method: CodecMethod
  op: 'encode' | 'decode'
  urlsafe: boolean
  padding: boolean
  wrapper: boolean
  style: 'escape' | 'list'
}

export function newStep(method: string = 'base64'): CodecStep {
  return {
    id: `s${Date.now().toString(36)}${Math.floor(Math.random() * 1000)}`,
    method: method as CodecMethod,
    op: 'encode',
    urlsafe: true,
    padding: true,
    wrapper: false,
    style: 'escape',
  }
}

/** method 是否有格式选项（用于 UI 显隐；codec-lab 自行控制，不经 manifest） */
export function methodHasOption(method: string, option: 'urlsafe' | 'padding' | 'wrapper' | 'style'): boolean {
  if (option === 'urlsafe' || option === 'padding') return method === 'base64url'
  if (option === 'wrapper') return method === 'base85'
  return method === 'unicode' // style
}

/** step + 输入 → devtools.codec 请求 */
export function buildCodecRequest(step: CodecStep, input: string): Record<string, unknown> {
  const req: Record<string, unknown> = { text: input, method: step.method, op: step.op }
  if (step.method === 'base64url') {
    req.urlsafe = step.urlsafe
    req.padding = step.padding
  } else if (step.method === 'base85') {
    req.wrapper = step.wrapper
  } else if (step.method === 'unicode') {
    req.style = step.style
  }
  return req
}

export interface StepOutcome {
  step: CodecStep
  ok: boolean
  text: string
  error: string
  usedWorker: boolean
}

export interface PipelineResult {
  outcomes: StepOutcome[]
  final: string
  stoppedAt: number // 首个失败步骤索引；全部成功 = steps.length
}

/** 单步执行：注入 invoke 便于测试；>2MB 自动转 worker（与 json-lab 同阈值） */
export async function runStep(step: CodecStep, input: string): Promise<StepOutcome> {
  const request = buildCodecRequest(step, input)
  const usedWorker = needsWorker(input)
  const result = usedWorker
    ? await invokeInWorker(CODEC_MODULE, request)
    : await Promise.resolve(getBox().then((b) => b.invoke(CODEC_MODULE, request)))
  const r = result as { ok?: boolean; error?: string; text?: string }
  if (r && r.ok === false) {
    return { step, ok: false, text: '', error: r.error ?? '未知错误', usedWorker }
  }
  return { step, ok: true, text: typeof r?.text === 'string' ? r.text : '', error: '', usedWorker }
}

/** 顺序执行整条流水线；某步失败即停止（错误返回该步 outcome） */
export async function runPipeline(
  input: string,
  steps: CodecStep[],
  exec: (step: CodecStep, input: string) => Promise<StepOutcome> = runStep,
): Promise<PipelineResult> {
  const outcomes: StepOutcome[] = []
  let current = input
  for (let i = 0; i < steps.length; i++) {
    const outcome = await exec(steps[i], current)
    outcomes.push(outcome)
    if (!outcome.ok) {
      return { outcomes, final: '', stoppedAt: i }
    }
    current = outcome.text
  }
  return { outcomes, final: current, stoppedAt: steps.length }
}
