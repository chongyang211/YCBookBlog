# 验收脚本（不随技能包发布）

`pptx-automation/` 是上架包；`tests/` 只在本地验收用，打包时排除。

```bash
cd 1.文档与文件处理

# 1) 触发词覆盖（无 Agent 运行时也能跑）
python3 tests/test_trigger.py

# 2) 发布前自检（15 项）
python3 tests/preflight.py pptx-automation

# 3) 环境探针（云端上架前必跑）
python3 pptx-automation/scripts/doctor.py

# 4) 端到端生成 + 三道 QA
npm install --prefix /tmp/pptxgen_probe pptxgenjs
NODE_PATH=/tmp/pptxgen_probe/node_modules node tests/gen_demo.js /tmp/demo.pptx \
  pptx-automation/templates/scenes/weekly-report.json
python3 pptx-automation/scripts/deck_theme.py /tmp/demo.pptx \
  pptx-automation/templates/scenes/weekly-report.json -o /tmp/demo_themed.pptx
python3 pptx-automation/scripts/deck_check.py /tmp/demo_themed.pptx
python3 pptx-automation/scripts/deck_extract.py /tmp/demo_themed.pptx
python3 pptx-automation/scripts/deck_thumbs.py /tmp/demo_themed.pptx --prefix demo
```

视觉 QA（`deck_thumbs`）需要 LibreOffice + Poppler；本机缺依赖时脚本会给中文安装提示并以退出码 3 降级，不算验收失败，但要在交付说明里注明「未做视觉复核」。
