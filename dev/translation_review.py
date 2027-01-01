"""Generate the bilingual review sheets for GitHub Pages and offline use."""
import argparse
from html import escape
from pathlib import Path
import tomllib

ROOT = Path(__file__).resolve().parents[1]
CATALOGS = ROOT / "mod/src/locales"
OFFLINE = ROOT / "mod/build"
DOCS = ROOT / "docs"
# Point sharing exists in the private beta only. The French sheet can be posted
# publicly, so it leaves these messages out.
PRIVATE = {
    "SourceProjectTip", "FileSoloNote", "UiMapCopyingSDElementsToGame", "UiNoticeBakeSoloOnly",
    "UiMapGuestBakeNote", "UiDriverOnFoot", "UiDriverUnknown",
    "HistoryStepSharedEdit", "HistoryStepCopySharedElement",
}
PRIVATE_PREFIXES = ("Crew", "UiCrew", "UiNoticeCrew", "UiShareDriver", "UiShareMyProject")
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


FRENCH_GROUPS = {
    "Slip": "Relevé",
    "Layer": "Calques et visibilité",
    "Qty": "Quantités, déblai et remblai",
    "Setting": "Réglages",
    "Bake": "Contrôles de conversion",
    "Plot": "Lectures sur la carte",
    "Prop": "Propriétés et plantation",
    "UiBake": "Messages de conversion",
    "Wheel": "Mesures du menu radial",
    "Foot": "Aide sur la carte",
    "World": "Étiquettes dans le monde et virages",
    "UiImport": "Importation",
    "UiOwners": "Propriétaires des groupes",
    "Legend": "Légende",
    "UiMenu": "Menus contextuels",
    "UiRamp": "Rampes",
    "UiSurvey": "Relevé et surcouche",
    "UiTrack": "Suivi et limiteur",
    "UiPass": "Passes de creusement",
    "UiInspector": "Inspecteur de machine",
    "UiNotice": "Retours d'action",
    "UiWheel": "Aide du menu radial",
    "UiRadial": "Menus radiaux",
    "UiKeys": "Touches",
    "UiCard": "Aide-mémoire des touches",
    "Ui": "Outils et actions",
    "File": "Fichiers et instantanés",
    "Check": "Contrôles du projet",
    "Profile": "Profil en long",
    "Map": "Carte",
    "Source": "Source du projet",
    "UiReader": "Lecture des fichiers",
    "Result": "Résultats des actions",
    "History": "Annuler et rétablir",
    "Draw": "Dessin",
    "Pad": "Plateformes",
    "Road": "Routes",
    "Snap": "Accrochage",
    "Preview": "Aperçu",
    "Dest": "Destination du dessin",
    "Reason": "Messages et avertissements",
}


def private(key):
    return key in PRIVATE or key.startswith(PRIVATE_PREFIXES)


def long_label(text, source):
    """A short label that grew enough to risk being cut off in a button or narrow panel."""
    return len(source) <= 30 and len(text) >= len(source) + 5 and len(text) > 1.5 * len(source)


def render(code="zh-CN"):
    french = code == "fr"
    english = tomllib.loads((CATALOGS / "en.toml").read_text("utf-8"))
    draft = tomllib.loads((CATALOGS / f"{code}.toml").read_text("utf-8"))
    groups = FRENCH_GROUPS if french else GROUPS
    header, missing, other, heads, top = (
        (FRENCH_HEADER, "À traduire", "Autres", ("ID", "Français (brouillon)", "Anglais"), "Haut de page ↑")
        if french else
        (HEADER, "待翻译 · Needs translation", "其他 · Other",
         ("编号 · ID", "简体中文 · Draft", "英文 · English"), "返回顶部 · Top ↑"))
    sections = {group: [] for group in groups}
    for key, source in english.items():
        if french and private(key):
            continue
        entry = draft.get(key)
        current = entry and entry["source"] == source
        text = entry["text"] if current else missing
        note = ('<small>Trop long ? '
                f'{len(text)} caractères, {len(source)} en anglais</small>'
                if french and current and long_label(text, source) else "")
        group = next((name for name in groups if key.startswith(name)), "Other")
        sections.setdefault(group, []).append(
            f'<tr id="{escape(key)}"><td><a href="#{escape(key)}">{escape(key)}</a></td>'
            f'<td>{escape(text)}{note}</td><td lang="en">{escape(source)}</td></tr>')
    page = [header]
    sections = {group: rows for group, rows in sections.items() if rows}
    for group in sections:
        page.append(f'<a href="#group-{group}">{groups.get(group, other)}</a>')
    page.append("</nav>")
    for group, rows in sections.items():
        page.append(f'<h2 id="group-{group}">{groups.get(group, other)}</h2>'
                    f'<table><thead><tr><th>{heads[0]}</th><th>{heads[1]}</th>'
                    f'<th>{heads[2]}</th></tr></thead><tbody>')
        page.extend(rows)
        page.append(f'</tbody></table><a href="#top">{top}</a>')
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


FRENCH_HEADER = """<!doctype html>
<html lang="fr"><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1">
<title>Relecture du français · Survey and Design</title>
<style>
body{color:#202c2a;background:#f6f5ef;margin:0;font:16px/1.6 system-ui,sans-serif}
main{max-width:1060px;margin:auto;padding:4vw}h1,h2{line-height:1.25}h2{margin-top:2em}
a{color:#00594d;text-underline-offset:3px}nav a{display:inline-block;margin:0 1em .5em 0}
textarea{width:100%;box-sizing:border-box;padding:1em;font:inherit;border:1px solid #71847e;background:white}
table{width:100%;border-collapse:collapse;table-layout:fixed;margin:1em 0}
th,td{text-align:left;padding:.7em;vertical-align:top;overflow-wrap:anywhere;border-bottom:1px solid #ccd4cd}
th{background:#164f48;color:white}td:first-child{font:14px/1.6 monospace}th:first-child{width:21%}
tr:target{background:#ffe49a}td[lang=en]{color:#485954}tr:hover{background:#fff4ce}
small{display:block;color:#8a3b00;font-size:13px}
@media(max-width:600px){th,td{padding:.45em}td:first-child{font-size:12px}body{font-size:15px}}
</style><body><main id="top">
<b>DIRT TOWN  /  SURVEY AND DESIGN</b>
<h1>Quelle phrase faut-il corriger&nbsp;?</h1>
<p>Survey and Design est un mod de Dirt Town pour tracer des routes et des plateformes, puis les terrasser à la bonne
hauteur. Sa traduction française est un brouillon automatique qu'aucun francophone n'a encore relu. Corriger un seul mot
aide déjà. Il n'est pas nécessaire d'avoir le jeu ou le mod.</p>
<p lang="en">This French text is a machine draft that no fluent speaker has reviewed. One suggestion is enough.
No game or mod required.</p>
<h2>Commencez par ces cinq questions</h2>
<ul>
<li><a href="#SlipCut">DÉBLAI</a> / <a href="#SlipFill">REMBLAI</a> · Le sol est 1 m trop haut&nbsp;: le mod affiche
«&nbsp;DÉBLAI 1.00 m&nbsp;». Il est 1 m trop bas&nbsp;: «&nbsp;REMBLAI 1.00 m&nbsp;». Voit-on tout de suite s'il faut
creuser ou ajouter de la terre&nbsp;?<br>
<span lang="en">Is it obvious whether to dig or add dirt?</span></li>
<li>«&nbsp;4 m³ <a href="#QtySpare">en trop</a>&nbsp;» / «&nbsp;4 m³ <a href="#QtyShort">manquants</a>&nbsp;» · Voit-on
s'il faut évacuer de la terre ou en apporter&nbsp;?<br>
<span lang="en">Is it clear when to haul dirt away or bring more in?</span></li>
<li><a href="#PadNew">Nouvelle plateforme</a> · Une zone de sol plate ou en pente, par exemple pour charger des camions.
«&nbsp;Plateforme&nbsp;» est-il le bon mot&nbsp;? Y a-t-il plus court&nbsp;?<br>
<span lang="en">What would you call a level or sloped pad for a loading area? Is there a shorter word?</span></li>
<li><a href="#UiTrackOnGrade">Au niveau</a> · Le godet ou le sol est à la hauteur prévue par le projet, même sur une
surface en pente. Est-ce clair, ou croit-on que la surface doit être horizontale&nbsp;?<br>
<span lang="en">This means at design height, even on a slope. Does it wrongly suggest a flat surface?</span></li>
<li><a href="#UiMapBakeBank">Convertir</a> · En anglais «&nbsp;Bake&nbsp;». Le mod plante des piquets du jeu à partir de
la route dessinée, qui reste inchangée. «&nbsp;Convertir&nbsp;» laisse-t-il croire que la route est remplacée&nbsp;?<br>
<span lang="en">Bake plants game stakes from your drawn road and leaves the road unchanged. Does this word suggest the road
is replaced?</span></li>
</ul>
<h2>Copier et répondre</h2>
<p>Cette page n'enregistre et n'envoie rien. Copiez votre suggestion, puis répondez là où vous avez vu l'invitation.
Indiquez l'ID de la ligne, dans la première colonne.</p>
<p lang="en">This page does not save or send your suggestion. Copy it, then reply where you saw the invitation.
Include the row ID from the first column.</p>
<textarea rows="4" aria-label="Suggestion">ID ou texte actuel :
Texte proposé :
Contexte ou raison (facultatif) :</textarea>
<p>Ctrl+F permet de chercher un texte. Gardez {0}, {1}, etc.&nbsp;: le jeu les remplace par des valeurs ou des noms.
Cherchez «&nbsp;Trop long&nbsp;» pour trouver les textes courts qui risquent d'être coupés à l'écran. Une version plus
courte y est particulièrement utile.</p>
<p lang="en">Keep {0}, {1} and similar markers. Search for "Trop long" to find labels that may not fit on screen.
Shorter wording helps most there.</p>
<nav>"""


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--check", action="store_true", help="Check the tracked pages without writing any files.")
    args = parser.parse_args()
    for code in ("zh-CN", "fr"):
        name, page = f"{code}-review.html", render(code)
        site = DOCS / name
        if args.check:
            if not site.is_file() or site.read_text(encoding="utf-8") != page:
                raise SystemExit(f"Missing or stale review page {name}. Run python -I dev/translation_review.py")
            print(f"Current: {site}")
            continue
        for path in (site, OFFLINE / name):
            path.parent.mkdir(parents=True, exist_ok=True)
            path.write_text(page, encoding="utf-8", newline="\n")
            print(path)


if __name__ == "__main__":
    main()
