#!/usr/bin/env python3
"""从大纲生成演示文稿页序规划。仅使用 Python 标准库。"""

import argparse
import json
import re
import sys
from pathlib import Path

SCENES = Path(__file__).resolve().parent.parent / "templates" / "scenes"

DEMO_OUTLINE = """# 本周工作汇报
## 封面信息
- 汇报周期 12 月第 1 周
- 汇报人 项目组
## 本周一句话结论
- 核心功能按期上线，遗留一项接口风险
## 关键指标完成情况
- 完成率 92%
- 新增用户 1200
- 回归缺陷 3 个
## 已完成事项
- 上线支付改造
- 完成回归测试
- 补齐监控看板
- 更新操作手册
## 计划与实际差异
- 联调延后 2 天
- 原因 第三方沙箱不稳
- 已追回 1 天
## 风险与阻塞
- 第三方接口偶发超时
- 需对方提供限流说明
- 升级路径已明确
## 下周计划与责任人
- 补齐告警规则 张三
- 完成容灾演练 李四
- 输出复盘报告 王五
"""


def parse_outline(text):
    doc = {"title": "", "sections": []}
    current = None
    for raw in text.splitlines():
        line = raw.strip()
        if not line:
            continue
        if line.startswith("## "):
            current = {"title": line[3:].strip(), "points": []}
            doc["sections"].append(current)
        elif line.startswith("# "):
            doc["title"] = line[2:].strip()
        elif re.match(r"^[-*]\s+", line) and current is not None:
            current["points"].append(re.sub(r"^[-*]\s+", "", line).strip())
    return doc


def build_plan(outline_text, scene_name):
    scene_path = SCENES / (scene_name + ".json")
    if not scene_path.is_file():
        raise SystemExit("找不到场景预设：" + str(scene_path))
    scene = json.loads(scene_path.read_text(encoding="utf-8"))
    doc = parse_outline(outline_text)
    sections = doc["sections"]
    pages = []
    for i, frame in enumerate(scene["page_order"]):
        section = sections[i] if i < len(sections) else None
        points = section["points"][: frame["points"]] if section else []
        title = doc["title"] if frame["layout"] == "封面" and doc["title"] else (
            section["title"] if section else frame["title"])
        pages.append({
            "page": frame["page"],
            "layout": frame["layout"],
            "title": title,
            "points": points,
            "expected_points": frame["points"],
            "source_section": section["title"] if section else "",
            "status": "ok" if len(points) >= frame["points"] else "待补",
        })
    return {
        "scene": scene["scene"],
        "display_name": scene["display_name"],
        "audience": scene["audience"],
        "duration_minutes": scene["duration_minutes"],
        "outline_title": doc["title"],
        "pages": pages,
        "theme": scene["theme"],
        "rules": scene["rules"],
        "summary": {
            "page_count": len(pages),
            "pending_pages": sum(1 for p in pages if p["status"] == "待补"),
            "sections_unused": max(0, len(sections) - len(pages)),
        },
    }


def main():
    ap = argparse.ArgumentParser(description="从大纲生成页序规划")
    ap.add_argument("--outline", help="Markdown 大纲文件路径")
    ap.add_argument("--scene", default="weekly-report", help="场景预设名")
    ap.add_argument("--output", help="写出规划 JSON 的路径")
    ap.add_argument("--demo", action="store_true", help="用内置示例大纲自测")
    args = ap.parse_args()

    if args.demo:
        text = DEMO_OUTLINE
    elif args.outline:
        text = Path(args.outline).read_text(encoding="utf-8")
    else:
        ap.error("需要 --outline <文件> 或 --demo")

    plan = build_plan(text, args.scene)
    summary = plan["summary"]
    print("场景：{}（{} 分钟 / 受众：{}）".format(
        plan["display_name"], plan["duration_minutes"], plan["audience"]))
    print("页序：共 {} 页，待补 {} 页，未使用章节 {} 个".format(
        summary["page_count"], summary["pending_pages"], summary["sections_unused"]))
    for p in plan["pages"]:
        print("  {:>2}. [{}] {} / {} 条要点 / {}".format(
            p["page"], p["layout"], p["title"], len(p["points"]), p["status"]))
    if args.output:
        Path(args.output).write_text(
            json.dumps(plan, ensure_ascii=False, indent=2) + "\n", encoding="utf-8")
        print("已写出：" + args.output)
    return 0 if summary["pending_pages"] == 0 else 2


if __name__ == "__main__":
    sys.exit(main())
