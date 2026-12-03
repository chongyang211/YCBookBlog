/* 端到端验收：按 pptx-automation/SKILL.md 的「生成」流程造一份 4 页文稿。
 * 运行环境：NODE_PATH 需包含 pptxgenjs 所在 node_modules。
 * 用法：node gen_demo.js 输出.pptx 场景.json
 */
const fs = require('fs');
const pptxgen = require('pptxgenjs');

async function main() {
  const out = process.argv[2] || '/tmp/demo.pptx';
  const scenePath = process.argv[3];
  const scene = scenePath ? JSON.parse(fs.readFileSync(scenePath, 'utf-8')) : null;
  const T = scene ? scene.theme.colors : {
    dk1: '26303B', lt1: 'FFFFFF', dk2: '2F5D8C', lt2: 'F4F6F8',
    accent1: '2F5D8C', accent2: '6C9BC0', accent3: '8A9AB'
  };
  const FONT = scene ? scene.theme.fonts.major : '微软雅黑';

  const pres = new pptxgen();
  pres.layout = 'LAYOUT_WIDE';                 // 13.3 x 7.5，先设画布
  pres.author = '演示文稿自动化验收';
  pres.company = '验收';                       // 不含 &，无需手工转义

  pres.defineSlideMaster({
    title: '封面版式',
    background: { color: T.accent1 },
    objects: [{
      placeholder: {
        options: { name: 'title', type: 'title', x: 0.7, y: 2.2, w: 11.5, h: 1.6,
          fontSize: 44, bold: true, color: 'FFFFFF', fontFace: FONT, align: 'left', margin: 0 },
        text: '（标题）'
      }
    }]
  });
  pres.defineSlideMaster({
    title: '内容版式',
    background: { color: 'FFFFFF' },
    objects: [
      { placeholder: { options: { name: 'title', type: 'title', x: 0.6, y: 0.45, w: 12, h: 0.8,
        fontSize: 30, bold: true, color: T.dk1, fontFace: FONT, margin: 0 }, text: '（标题）' } },
      { placeholder: { options: { name: 'body', type: 'body', x: 0.6, y: 1.6, w: 12, h: 4.8,
        fontSize: 16, color: T.dk1, fontFace: FONT, margin: 0 }, text: '（正文）' } }
    ]
  });

  // 页 1 封面
  let s = pres.addSlide({ masterName: '封面版式' });
  s.addText('2026 年三季度经营汇报', { placeholder: 'title' });
  s.addNotes('开场先说结论：GMV 达成率 108%。');

  // 页 2 结论页
  pres.addSection({ title: '结论' });
  s = pres.addSlide({ masterName: '内容版式', sectionTitle: '结论' });
  s.addText('本期结论：增长达标，风险集中在履约', { placeholder: 'title' });
  s.addText([
    { text: 'GMV 达成 108%，环比 +12%', options: { bullet: true, breakLine: true, paraSpaceAfter: 12 } },
    { text: '履约时效下降 1.2 天，需增派华东仓', options: { bullet: true, breakLine: true, paraSpaceAfter: 12 } },
    { text: '下期需决策：是否追加自动化投入', options: { bullet: true } }
  ], { placeholder: 'body' });

  // 页 3 数据页（原生图表）
  s = pres.addSlide({ masterName: '内容版式', sectionTitle: '结论' });
  s.addText('月度 GMV 走势', { placeholder: 'title' });
  s.addChart('bar', [{ name: 'GMV（万元）', labels: ['7 月', '8 月', '9 月'], values: [120, 150, 178] }], {
    x: 0.8, y: 1.8, w: 11.5, h: 4.8,
    showTitle: true, title: '月度 GMV（万元）', titleFontFace: '+mn-lt',
    showValue: true, dataLabelPosition: 'outEnd',
    chartColors: [T.accent1], showLegend: false,
    catAxisLabelColor: T.dk2, valAxisLabelColor: T.dk2,
    valGridLine: { color: T.lt2, size: 1 }, catGridLine: { style: 'none' }
  });

  // 页 4 收尾
  s = pres.addSlide({ masterName: '封面版式', sectionTitle: '结论' });
  s.addText('请决策：追加自动化投入', { placeholder: 'title' });

  await pres.writeFile({ fileName: out });
  console.log('生成：' + out + '（4 页，含原生图表与备注）');
}

main().catch(e => { console.error(e); process.exit(1); });
