// json-lab 内置示例（spec G7：嵌套对象 / 大数组 / 大数字与浮点 / 转义文本）

export interface LabExample {
  name: string
  text: string
}

export const EXAMPLES: LabExample[] = [
  {
    name: '嵌套对象',
    text: JSON.stringify(
      {
        name: '百宝箱',
        version: '2.0.2',
        categories: ['devtools', 'security', 'text'],
        active: true,
        profile: { theme: 'auto', language: 'zh-CN', notify: false },
      },
      null,
      2,
    ),
  },
  {
    name: '大数组',
    text: JSON.stringify(
      {
        items: Array.from({ length: 50 }, (_, i) => ({
          id: i + 1,
          name: `item-${i + 1}`,
          qty: (i % 5) + 1,
        })),
      },
      null,
      2,
    ),
  },
  {
    name: '大数字与浮点',
    text: JSON.stringify({
      maxUint64: 18446744073709551615,
      maxInt64: 9223372036854775807,
      pi: 0.1,
      tiny: 1e-7,
      big: 1e21,
    }),
  },
  {
    name: '转义文本',
    text: 'a"b\\c\n百宝箱\tend',
  },
]
