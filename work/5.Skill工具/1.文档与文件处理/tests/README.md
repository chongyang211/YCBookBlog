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

# 5) 重新打包（务必排除 bundled/ 参考副本）
python3 - <<'PY'
import os, zipfile
p='dist/pptx-automation-v2.0.0.zip'
if os.path.exists(p): os.remove(p)
with zipfile.ZipFile(p,'w',zipfile.ZIP_DEFLATED) as z:
    for b,dirs,fs in os.walk('pptx-automation'):
        dirs[:]=[d for d in dirs if d not in ('bundled','__pycache__')]
        for f in sorted(fs):
            if f.endswith('.pyc') or f=='.DS_Store': continue
            z.write(os.path.join(b,f), os.path.join(b,f))
PY

视觉 QA（`deck_thumbs`）需要 LibreOffice + Poppler；本机缺依赖时脚本会给中文安装提示并以退出码 3 降级，不算验收失败，但要在交付说明里注明「未做视觉复核」。

`pptx-automation/bundled/` 是 19 个上游技能的参考副本（13 MB，第三方 Apache-2.0），**不进发布包**；清单见 `bundled/manifest.json`。
