"""Generate the same bilingual review sheet for GitHub Pages and offline use."""
import argparse
from html import escape
from pathlib import Path
import tomllib

ROOT = Path(__file__).resolve().parents[1]
CATALOGS = ROOT / "mod/src/locales"
OUTPUT = ROOT / "mod/build/zh-CN-review.html"
SITE = ROOT / "docs" / OUTPUT.name
GROUPS = {
    "Slip": "测量读数 · Survey slip",
    "Layer": "图层与可见性 · Layers and visibility",
    "Qty": "工程量与挖填方 · Quantities and cut/fill",
    "Setting": "设置 · Settings",
    "Bake": "放样检查 · Bake checks",
    "Plot": "地图读数 · Map readings",
    "Prop": "属性与放样 · Properties and planting",
    "UiBake": "放样提示 · Bake prompts",
    "Wheel": "轮盘读数 · Radial measurements",
    "Foot": "地图操作提示 · Map prompts",
    "World": "世界标签与弯道 · World labels and bends",
    "UiImport": "导入 · Import",
    "UiOwners": "组所有者 · Group owners",
    "Legend": "图例 · Legend",
    "UiMenu": "右键菜单 · Context menus",
    "UiRamp": "坡道 · Ramps",
    "UiSurvey": "测量与叠加层 · Survey and overlay",
    "UiTrack": "跟踪与限制器 · Tracking and limiter",
    "UiPass": "分层开挖 · Dig passes",
    "UiInspector": "机器检查器 · Machine Inspector",
    "UiNotice": "操作反馈 · Action notices",
    "UiWheel": "轮盘提示 · Radial prompts",
    "UiRadial": "轮盘 · Radial menus",
    "UiKeys": "快捷键 · Keys",
    "UiCard": "快捷键表 · Key card",
    "Ui": "工具与操作 · Tools and actions",
    "File": "文件与快照 · Files and snapshots",
    "Check": "设计检查 · Design checks",
    "Profile": "道路纵断面 · Road profile",
    "Map": "地图 · Map",
    "Source": "设计来源 · Design source",
    "UiReader": "文件读取 · File reader",
    "Result": "操作结果 · Action results",
    "History": "撤销与重做 · Undo and redo",
    "Draw": "绘制工具 · Drawing",
    "Pad": "场坪 · Pads",
    "Road": "道路 · Roads",
    "Snap": "捕捉 · Snapping",
    "Preview": "预览 · Preview",
    "Dest": "绘制目标 · Destination",
    "Reason": "提示与警告 · Messages and warnings",
}


def render():
    english = tomllib.loads((CATALOGS / "en.toml").read_text("utf-8"))
    chinese = tomllib.loads((CATALOGS / "zh-CN.toml").read_text("utf-8"))
    sections = {group: [] for group in GROUPS}
    for key, source in english.items():
        entry = chinese.get(key)
        text = entry["text"] if entry and entry["source"] == source else "待翻译 · Needs translation"
        group = next((name for name in GROUPS if key.startswith(name)), "Other")
        sections.setdefault(group, []).append(
            f'<tr id="{escape(key)}"><td><a href="#{escape(key)}">{escape(key)}</a></td>'
            f'<td>{escape(text)}</td><td lang="en">{escape(source)}</td></tr>')
    page = [HEADER]
    sections = {group: rows for group, rows in sections.items() if rows}
    for group in sections:
        page.append(f'<a href="#group-{group}">{GROUPS.get(group, "其他 · Other")}</a>')
    page.append("</nav>")
    for group, rows in sections.items():
        page.append(f'<h2 id="group-{group}">{GROUPS.get(group, "其他 · Other")}</h2>'
                    '<table><thead><tr><th>编号 · ID</th><th>简体中文 · Draft</th>'
                    '<th>英文 · English</th></tr></thead><tbody>')
        page.extend(rows)
        page.append('</tbody></table><a href="#top">返回顶部 · Top ↑</a>')
    page.append("</main></body></html>")
    return "\n".join(page) + "\n"


HEADER = """<!doctype html>
<html lang="zh-CN"><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1">
<title>简体中文校对 · Survey and Design</title>
<style>
body{color:#202c2a;background:#f6f5ef;margin:0;font:16px/1.6 system-ui,"Microsoft YaHei",sans-serif}
main{max-width:1060px;margin:auto;padding:4vw}h1,h2{line-height:1.25}h2{margin-top:2em}
a{color:#00594d;text-underline-offset:3px}nav a{display:inline-block;margin:0 1em .5em 0}
textarea{width:100%;box-sizing:border-box;padding:1em;font:inherit;border:1px solid #71847e;background:white}
table{width:100%;border-collapse:collapse;table-layout:fixed;margin:1em 0}
th,td{text-align:left;padding:.7em;vertical-align:top;overflow-wrap:anywhere;border-bottom:1px solid #ccd4cd}
th{background:#164f48;color:white}td:first-child{font:14px/1.6 monospace}th:first-child{width:21%}
tr:target{background:#ffe49a}td[lang=en]{color:#485954}tr:hover{background:#fff4ce}
@media(max-width:600px){th,td{padding:.45em}td:first-child{font-size:12px}body{font-size:15px}}
</style><body><main id="top">
<b>DIRT TOWN  /  SURVEY AND DESIGN</b>
<h1>哪句话需要改？ · Help improve the Chinese translation</h1>
<p>这是简体中文初稿。无需安装游戏或模组，改一个词也有帮助。点击下方表格中的编号即可获取该条译文的链接。</p>
<p lang="en">One suggestion is enough. No game or mod required. These are draft translations.
Select a row ID to link directly to a phrase.</p>
<h2>从这五个例子开始 · Five examples</h2>
<ul>
<li><a href="#SlipCut">需挖</a> / <a href="#SlipFill">需填</a> · 地面比设计标高高 1 m 时，显示“需挖 1.00 m”。低 1 m 时，显示“需填 1.00 m”。能一眼看懂要挖还是要填吗？<br>
Ground above design needs cutting. Ground below design needs filling. Is the direction obvious?</li>
<li>挖方 12 m³，填方 8 m³，显示“<a href="#QtySpare">富余</a> 4 m³”。反过来则显示“<a href="#QtyShort">不足</a> 4 m³”。能看出需要运走土还是运来土吗？<br>
Cut 12 m³ and fill 8 m³ leaves 4 m³ spare. Reverse the amounts and you are 4 m³ short. Is it clear when to haul dirt away or bring more in?</li>
<li><a href="#PadNew">新建场坪</a> · 给装卸区画一块有设计标高的地面，可以是水平的，也可以有坡度。你会怎么称呼它？<br>
What would you call a level or sloped pad for a loading area?</li>
<li><a href="#DestExtend">续接</a> · 选择已有道路，从端点继续画。这个词是否清楚？<br>
Does this tell you that drawing continues from the end of an existing road?</li>
<li><a href="#SettingRadius">默认平曲线半径</a>影响道路转弯的急缓，<a href="#SettingGradeRadius">竖曲线半径</a>影响坡顶和坡底的平缓程度。这两个名称容易区分吗？<br>
One radius controls how sharply the road turns. The other smooths crests and dips. Can you tell which setting does which?</li>
</ul>
<h2>复制后回复 · Copy and reply</h2>
<p>本页不会保存或提交内容。请先复制建议，再到看到邀请的地方回复，或登录 GitHub 在
<a href="https://github.com/SRP1612/dirttown-survey-design/issues/51">#51</a> 留言。截图可选，请先遮住个人信息。</p>
<p lang="en">This page does not save or send your suggestion. Copy it before leaving, then reply where you saw the invitation
or sign in to comment on <a href="https://github.com/SRP1612/dirttown-survey-design/issues/51">GitHub #51</a>.
Screenshots are optional. Hide personal details.</p>
<textarea rows="4" aria-label="修改建议 · Suggestion">编号或原文 / ID or current wording
建议译法 / Suggested wording
使用场景或原因（可选） / Context or reason (optional)</textarea>
<p>按 Ctrl+F 查找文字。{0}、{1} 等代表游戏中的数值、名称或其他文字。<br>
Find a phrase with Ctrl+F. Keep {0}, {1} and similar markers for values, names or other text.</p>
<nav>"""


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--check", action="store_true", help="Check the tracked page without writing any files.")
    args = parser.parse_args()
    page = render()
    if args.check:
        if not SITE.is_file() or SITE.read_text(encoding="utf-8") != page:
            raise SystemExit("Missing or stale review page. Run python -I dev/translation_review.py")
        print(f"Current: {SITE}")
        return
    for path in (SITE, OUTPUT):
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_text(page, encoding="utf-8", newline="\n")
        print(path)


if __name__ == "__main__":
    main()
