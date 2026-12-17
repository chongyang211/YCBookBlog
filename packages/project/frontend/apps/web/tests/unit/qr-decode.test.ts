// qr-decode.test —— DEV-9 F1：识别通道分支与摄像头错误文案（jsdom 无 BarcodeDetector / 摄像头）
import { beforeEach, describe, expect, it, vi } from 'vitest'

vi.mock('jsqr', () => ({
  default: vi.fn(() => ({ data: 'MOCKED-QR' })),
}))

import {
  hasBarcodeDetector,
  openCamera,
} from '../../src/workspaces/qr-decode'

describe('hasBarcodeDetector', () => {
  it('jsdom 无 BarcodeDetector → false', () => {
    expect(hasBarcodeDetector()).toBe(false)
  })
})

describe('openCamera', () => {
  beforeEach(() => {
    // 清掉可能存在的 mediaDevices，走「不支持」分支
    Object.defineProperty(navigator, 'mediaDevices', {
      value: undefined,
      configurable: true,
    })
  })

  it('无 mediaDevices → 明确提示安全上下文', async () => {
    await expect(openCamera()).rejects.toThrow('不支持摄像头')
  })

  it('权限拒绝 → 提示允许摄像头访问', async () => {
    Object.defineProperty(navigator, 'mediaDevices', {
      value: {
        getUserMedia: vi.fn().mockRejectedValue(Object.assign(new Error('denied'), { name: 'NotAllowedError' })),
      },
      configurable: true,
    })
    await expect(openCamera()).rejects.toThrow('权限被拒绝')
  })

  it('无设备 → 提示未找到摄像头', async () => {
    Object.defineProperty(navigator, 'mediaDevices', {
      value: {
        getUserMedia: vi.fn().mockRejectedValue(Object.assign(new Error('nope'), { name: 'NotFoundError' })),
      },
      configurable: true,
    })
    await expect(openCamera()).rejects.toThrow('未找到可用摄像头')
  })
})
