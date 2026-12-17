// qr-studio 模板定义（DEV-9 F1）：九类内容模板的字段表单与请求组装
// payload 拼装在核心 devtools.qrcode op=template（spec §8.1）

export type FieldType = 'text' | 'textarea' | 'select' | 'number'

export interface TemplateField {
  key: string
  label: string
  type: FieldType
  options?: string[]
  placeholder?: string
  required?: boolean
}

export interface TemplateDef {
  id: string
  label: string
  fields: TemplateField[]
}

export const TEMPLATES: TemplateDef[] = [
  {
    id: 'text',
    label: '文本',
    fields: [{ key: 'text', label: '内容', type: 'textarea', required: true }],
  },
  {
    id: 'url',
    label: '网址',
    fields: [{ key: 'url', label: 'URL', type: 'text', required: true, placeholder: 'https://…' }],
  },
  {
    id: 'wifi',
    label: 'WiFi',
    fields: [
      { key: 'ssid', label: '网络名称 (SSID)', type: 'text', required: true },
      { key: 'password', label: '密码', type: 'text', placeholder: 'nopass 时可留空' },
      { key: 'encryption', label: '加密方式', type: 'select', options: ['WPA', 'WEP', 'nopass'] },
      { key: 'hidden', label: '隐藏网络', type: 'select', options: ['false', 'true'] },
    ],
  },
  {
    id: 'vcard',
    label: '名片 (vCard)',
    fields: [
      { key: 'full_name', label: '姓名', type: 'text', required: true },
      { key: 'org', label: '组织', type: 'text' },
      { key: 'title', label: '职务', type: 'text' },
      { key: 'phone', label: '电话', type: 'text' },
      { key: 'email', label: '邮箱', type: 'text' },
      { key: 'url', label: '网址', type: 'text' },
      { key: 'address', label: '地址', type: 'text' },
      { key: 'note', label: '备注', type: 'textarea' },
    ],
  },
  {
    id: 'mecard',
    label: 'MeCard',
    fields: [
      { key: 'name', label: '姓名', type: 'text', required: true },
      { key: 'phone', label: '电话', type: 'text' },
      { key: 'email', label: '邮箱', type: 'text' },
      { key: 'url', label: '网址', type: 'text' },
      { key: 'memo', label: '备注', type: 'text' },
    ],
  },
  {
    id: 'sms',
    label: '短信',
    fields: [
      { key: 'phone', label: '号码', type: 'text', required: true },
      { key: 'message', label: '内容', type: 'textarea' },
    ],
  },
  {
    id: 'mailto',
    label: '邮件',
    fields: [
      { key: 'email', label: '收件人', type: 'text', required: true },
      { key: 'subject', label: '主题', type: 'text' },
      { key: 'body', label: '正文', type: 'textarea' },
    ],
  },
  {
    id: 'tel',
    label: '电话',
    fields: [{ key: 'phone', label: '号码', type: 'text', required: true }],
  },
  {
    id: 'geo',
    label: '地理位置',
    fields: [
      { key: 'lat', label: '纬度', type: 'text', required: true, placeholder: '39.9' },
      { key: 'lng', label: '经度', type: 'text', required: true, placeholder: '116.4' },
    ],
  },
]

export function templateById(id: string): TemplateDef | undefined {
  return TEMPLATES.find((t) => t.id === id)
}

/* 表单字符串值 → 核心请求 fields（hidden/数字等按需转换） */
export function buildTemplateFields(
  tpl: TemplateDef,
  form: Record<string, string>,
): Record<string, unknown> {
  const out: Record<string, unknown> = {}
  for (const f of tpl.fields) {
    const raw = (form[f.key] ?? '').trim()
    if (raw === '') continue
    if (f.type === 'number') out[f.key] = Number(raw)
    else if (f.key === 'hidden') out[f.key] = raw === 'true'
    else out[f.key] = raw
  }
  return out
}

/* 必填校验：返回缺失字段 label 列表 */
export function missingRequired(tpl: TemplateDef, form: Record<string, string>): string[] {
  return tpl.fields
    .filter((f) => f.required && (form[f.key] ?? '').trim() === '')
    .map((f) => f.label)
}
