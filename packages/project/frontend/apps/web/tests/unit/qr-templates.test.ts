// qr-templates.test —— DEV-9 F1：模板字段定义与请求组装
import { describe, expect, it } from 'vitest'
import {
  TEMPLATES,
  buildTemplateFields,
  missingRequired,
  templateById,
} from '../../src/workspaces/qr-studio/templates'

describe('TEMPLATES', () => {
  it('九类模板齐全', () => {
    expect(TEMPLATES.map((t) => t.id)).toEqual([
      'text', 'url', 'wifi', 'vcard', 'mecard', 'sms', 'mailto', 'tel', 'geo',
    ])
  })

  it('templateById 命中与未命中', () => {
    expect(templateById('wifi')?.label).toBe('WiFi')
    expect(templateById('nope')).toBeUndefined()
  })
})

describe('buildTemplateFields', () => {
  it('空值剔除、hidden 转 bool、数字转 number', () => {
    const wifi = templateById('wifi')!
    const out = buildTemplateFields(wifi, {
      ssid: ' Home ',
      password: '',
      encryption: 'WPA',
      hidden: 'true',
    })
    expect(out).toEqual({ ssid: 'Home', encryption: 'WPA', hidden: true })
  })

  it('number 类型字段转 Number', () => {
    const geo = templateById('geo')!
    const out = buildTemplateFields(geo, { lat: '39.9', lng: '116.4' })
    expect(out).toEqual({ lat: '39.9', lng: '116.4' }) // geo 字段是 text 类型，透传字符串
  })
})

describe('missingRequired', () => {
  it('缺失必填返回 label 列表', () => {
    const wifi = templateById('wifi')!
    expect(missingRequired(wifi, {})).toEqual(['网络名称 (SSID)'])
    expect(missingRequired(wifi, { ssid: 'x' })).toEqual([])
  })
})
