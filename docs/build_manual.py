"""Build a CAD-manual-styled HTML (and PDF via Edge headless) from docs/GUIDE.md.

The base build uses only the standard library. For PDF bookmarks and printed
chapter start pages, run uv run --with pymupdf docs/build_manual.py.
"""
import html
import shutil
import tempfile
import time
import pathlib
import re
import subprocess
import sys
from urllib.parse import unquote

REPO = pathlib.Path(__file__).resolve().parent.parent
MD_PATH = REPO / "docs" / "GUIDE.md"
HTML_PATH = REPO / "docs" / "GUIDE.html"
PDF_PATH = REPO / "docs" / "GUIDE.pdf"
_ver = re.search(r'^\s*version\s*=\s*"([^"]+)"', (REPO / "mod" / "mod.toml").read_text(encoding="utf-8"), re.M)
MOD_VERSION = _ver.group(1) if _ver else "?"


# Keep bookmarks to the old numbered chapters working on the published site.
LEGACY_ANCHORS = {
    "first-steps": "quick-start",
    "1-installation--first-launch": "installation",
    "tools": "design-tools",
    "projects-and-multiplayer": "project-files-and-sharing",
    "2-quick-start-your-first-level-pad-in-5-minutes": "your-first-level-pad",
    "3-the-survey-slip-hud": "survey-slip",
    "4-the-world-overlay": "world-overlay",
    "5-the-site-map--live-stick-editing": "site-map",
    "6-original-ground--cutfill-volumes": "ground-survey",
    "7-roads-curves-banked-turns-superelevation--baking": "road-alignments-and-curves",
    "71-road-alignments-and-curves": "road-alignments-and-curves",
    "72-banked-curves-superelevation": "banked-curves-superelevation",
    "73-baking-a-banked-road-to-pad-sticks-ctrlnum6": "baking-a-banked-road-to-pad-sticks-ctrlnum6",
    "74-sd-contour-tracking-ctrlt": "sd-contour-tracking-ctrlt",
    "8-sharing-importing--per-save-files": "project-files-and-sharing",
    "81-folders-export-and-import": "folders-export-and-import",
    "82-per-save-files": "per-save-files",
    "9-multiplayer-group-owners-ctrlg": "multiplayer-group-owners-ctrlg",
    "10-settings-reference-key-reference-debug-dumps--troubleshooting": "setup-and-troubleshooting",
    "101-settings": "settings-reference",
    "102-keys": "keys",
    "103-f8-debug-dumps-and-bug-reporting": "f8-debug-dumps-and-bug-reporting",
    "104-troubleshooting-and-faq": "troubleshooting-and-faq",
    "11-civil-3d-integration": "civil-3d-integration",
    "111-overview-and-coordinates": "overview-and-coordinates",
    "112-exporting-terrain-and-designs": "exporting-terrain-and-designs",
    "113-importing-dirt-town-files-into-civil-3d": "importing-dirt-town-files-into-civil-3d",
    "114-drawing-and-naming-feature-lines-in-civil-3d": "drawing-and-naming-feature-lines-in-civil-3d",
    "115-exporting-from-civil-3d": "exporting-from-civil-3d",
    "116-bringing-a-civil-3d-design-back-into-dirt-town": "bringing-a-civil-3d-design-back-into-dirt-town",
    "117-troubleshooting-civil-3d-tools": "troubleshooting-civil-3d-tools",
    "contents": "table-of-contents",
    "other-rows": "tracking-and-point-details",
    "step-by-step": "bake-a-game-stakes-road",
    "selecting-with-the-numpad": "picking-a-stake",
    "live-editing-keys-walking-or-driving": "editing-sticks",
    "picking-a-stick-without-the-map": "picking-a-stake",
    "typing-a-height-after-num5": "type-a-height",
    "original-ground": "survey-panel"
}


def slugify(text: str) -> str:
    plain = re.sub(r"`([^`]+)`", r"\1", text)
    plain = re.sub(r"\[([^\]]+)\]\([^)]+\)", r"\1", plain)
    plain = plain.lower().strip()
    plain = re.sub(r"[^\w\s-]", "", plain)
    plain = re.sub(r"\s", "-", plain)
    return plain


def inline_md(text: str) -> str:
    # Protect inline code first
    code_tokens: list[str] = []

    def stash_code(m: re.Match) -> str:
        raw = m.group(1)
        # Render keyboard shortcuts as <kbd> when they look like key combos
        if re.fullmatch(
            r"(?:Ctrl\+|Shift\+|Alt\+)*(?:Numpad\s*[0-9.*\/+-]|Num[0-9.*\/+-]|F[1-9]|F1[0-2]|PageUp|PageDown|Home|End|Insert|Enter|Esc|Delete|Backspace|Shift|[A-Z])",
            raw,
        ):
            token = f"<kbd>{html.escape(raw)}</kbd>"
        else:
            token = f"<code>{html.escape(raw)}</code>"
        code_tokens.append(token)
        return f"\x00CODE{len(code_tokens)-1}\x00"

    text = re.sub(r"`([^`]+)`", stash_code, text)
    text = html.escape(text)

    # Links [label](url)
    def repl_link(m: re.Match) -> str:
        label, url = m.group(1), m.group(2)
        return f'<a href="{url}">{label}</a>'

    text = re.sub(r"\[([^\]]+)\]\(([^)]+)\)", repl_link, text)

    # Bold + italic, bold, italic
    text = re.sub(r"\*\*\*([^*]+)\*\*\*", r"<strong><em>\1</em></strong>", text)
    text = re.sub(r"\*\*([^*]+)\*\*", r"<strong>\1</strong>", text)
    text = re.sub(r"(?<!\*)\*([^*]+)\*(?!\*)", r"<em>\1</em>", text)

    # Restore code tokens
    for i, tok in enumerate(code_tokens):
        text = text.replace(f"\x00CODE{i}\x00", tok)
    return text


def render_markdown(md_text: str) -> tuple[str, list[tuple[int, str, str]]]:
    lines = md_text.splitlines()
    out: list[str] = []
    toc: list[tuple[int, str, str]] = []
    heading_ids = set()
    fig_num = 0
    image_pattern = r"!\[([^\]]*)\]\(([^)]+)\)"
    i = 0
    n = len(lines)

    while i < n:
        line = lines[i]

        # Skip top H1
        if i == 0 and line.startswith("# "):
            i += 1
            continue

        # Blank line
        if not line.strip():
            i += 1
            continue

        # Keep the long reference for existing bindings folded in the web guide.
        if line in {"<!-- BEGIN generated action bindings -->", "<!-- END generated action bindings -->"}:
            i += 1
            continue
        summary = re.fullmatch(r"<details><summary>([^<]+)</summary>", line)
        if summary or line == "</details>":
            out.append(f'<details class="reference"><summary>{html.escape(summary[1])}</summary>'
                       if summary else "</details>")
            i += 1
            continue

        # Horizontal rule
        if re.fullmatch(r"-{3,}|\*{3,}", line.strip()):
            out.append('<hr class="section-rule">')
            i += 1
            continue

        # Fenced code block
        fence = re.match(r"^```(\w*)\s*$", line)
        if fence:
            lang = fence.group(1) or "text"
            code_lines = []
            i += 1
            while i < n and not lines[i].startswith("```"):
                code_lines.append(lines[i])
                i += 1
            i += 1  # closing fence
            code_html = html.escape("\n".join(code_lines))
            out.append(
                f'<div class="code-wrap"><div class="code-lang">{html.escape(lang.upper())}</div>'
                f'<pre><code class="lang-{html.escape(lang)}">{code_html}</code></pre></div>'
            )
            continue

        # Linked posters keep motion opt-in and give print a stable frame.
        clip = re.fullmatch(r"\[" + image_pattern + r"\]\((media/[^)]+\.(?:mp4|gif))\)", line.strip())
        img_m = clip or re.fullmatch(image_pattern, line.strip())
        if img_m:
            alt, src = map(html.escape, img_m.group(1, 2))
            fig_num += 1
            caption = alt
            if clip and clip.group(3).endswith(".gif"):
                movie = html.escape(clip.group(3))
                media = (
                    f'<a href="{movie}" class="fig-link" data-fig="{fig_num}" data-caption="{alt}">'
                    f'<img src="{src}" alt="{alt}"><span class="play-gif">Play GIF</span></a>'
                )
            elif clip:
                movie = html.escape(clip.group(3))
                caption = f'<span>{alt} <a class="still-link" href="{src}">Open full-size still</a></span>'
                media = (
                    f'<video controls muted playsinline preload="none" poster="{src}" aria-label="{alt}">'
                    f'<source src="{movie}" type="video/mp4"><a href="{movie}">Watch clip</a></video>'
                    f'<img class="print-still" src="{src}" alt="{alt}">'
                )
            else:
                media = (
                    f'<a href="{src}" class="fig-link" data-fig="{fig_num}" data-caption="{alt}">'
                    f'<img src="{src}" alt="{alt}"></a>'
                )
            out.append(
                f'<figure class="cad-figure">{media}'
                f'<figcaption><span class="fig-tag">FIG. {fig_num:02d}</span> {caption}</figcaption>'
                f"</figure>"
            )
            i += 1
            continue

        # Headings
        h_m = re.match(r"^(#{2,5})\s+(.*)$", line)
        if h_m:
            level = len(h_m.group(1))
            raw_title = h_m.group(2).strip()
            slug = base = slugify(raw_title)
            suffix = 0
            while slug in heading_ids:
                suffix += 1
                slug = f"{base}-{suffix}"
            heading_ids.add(slug)
            if level in (2, 3, 4):
                toc.append((level, raw_title, slug))
            cls = ' class="chapter-heading"' if level == 2 else ""
            aliases = "".join(f'<span id="{old}"></span>' for old, target in LEGACY_ANCHORS.items() if target == slug)
            out.append(f'<h{level} id="{slug}"{cls}>{aliases}{inline_md(raw_title)}</h{level}>')
            i += 1
            continue

        # Blockquote with optional GitHub alert
        if line.lstrip().startswith(">"):
            bq_lines = []
            while i < n and lines[i].lstrip().startswith(">"):
                bq_lines.append(re.sub(r"^\s*>\s?", "", lines[i]))
                i += 1
            joined = "\n".join(bq_lines).strip()
            # GitHub alert syntax [!NOTE], [!TIP], [!IMPORTANT], [!WARNING], [!CAUTION]
            alert_m = re.match(r"^\[!(NOTE|TIP|IMPORTANT|WARNING|CAUTION)\]\s*\n?", joined, re.I)
            if alert_m:
                kind = alert_m.group(1).upper()
                body = joined[alert_m.end():].strip()
                out.append(
                    f'<div class="callout callout-{kind.lower()}">'
                    f'<div class="callout-title">{kind}</div>'
                    f'<div class="callout-body">{inline_md(body)}</div></div>'
                )
            else:
                # Render paragraphs / bullet items inside blockquote
                bq_parts = []
                for bl in bq_lines:
                    s = bl.strip()
                    if not s:
                        continue
                    if s.startswith("- "):
                        bq_parts.append(f"<li>{inline_md(s[2:])}</li>")
                    else:
                        bq_parts.append(f"<p>{inline_md(s)}</p>")
                body_html = "\n".join(bq_parts)
                if "<li>" in body_html:
                    body_html = re.sub(r"(<li>.*?</li>(?:\n<li>.*?</li>)*)", r"<ul>\1</ul>", body_html, flags=re.S)
                out.append(f'<blockquote class="callout callout-note">{body_html}</blockquote>')
            continue

        # Markdown Table
        if "|" in line and i + 1 < n and re.match(r"^\s*\|?[\s:-]+\|[\s|:-]*$", lines[i + 1]):
            def split_row(r: str) -> list[str]:
                r = r.strip()
                if r.startswith("|"):
                    r = r[1:]
                if r.endswith("|"):
                    r = r[:-1]
                return [c.strip() for c in r.split("|")]

            headers = split_row(line)
            i += 2  # skip header + separator
            rows = []
            while i < n and "|" in lines[i] and lines[i].strip():
                rows.append(split_row(lines[i]))
                i += 1
            thead = "".join(f"<th>{inline_md(h)}</th>" for h in headers)
            tbody_rows = []
            for r in rows:
                cells = "".join(f"<td>{inline_md(c)}</td>" for c in r)
                tbody_rows.append(f"<tr>{cells}</tr>")
            out.append(
                f'<div class="table-wrap"><table><thead><tr>{thead}</tr></thead>'
                f'<tbody>{"".join(tbody_rows)}</tbody></table></div>'
            )
            continue

        # Unordered or Ordered List
        ul_m = re.match(r"^(\s*)[-*]\s+(.*)$", line)
        ol_m = re.match(r"^(\s*)\d+\.\s+(.*)$", line)
        if ul_m or ol_m:
            tag = "ul" if ul_m else "ol"
            start = int(ol_m.group(0).split(".")[0]) if ol_m else 1
            attr = f' start="{start}"' if start != 1 else ""
            items: list[str] = []
            while i < n:
                cur = lines[i]
                m_u = re.match(r"^(\s*)[-*]\s+(.*)$", cur)
                m_o = re.match(r"^(\s*)\d+\.\s+(.*)$", cur)
                if (tag == "ul" and m_u) or (tag == "ol" and (m_o or (m_u and m_u.group(1)))):
                    m = m_u or m_o
                    indent = len(m.group(1))
                    item_txt = m.group(2).strip()
                    i += 1
                    # Continuation lines indented
                    while i < n and lines[i].startswith("  ") and not re.match(r"^\s*([-*]|\d+\.)\s+", lines[i]):
                        if lines[i].strip():
                            item_txt += " " + lines[i].strip()
                        i += 1
                    if indent >= 2 and items:
                        items[-1] += f'<div class="sub-item">&bull; {inline_md(item_txt)}</div>'
                    else:
                        items.append(inline_md(item_txt))
                elif cur.strip() == "":
                    # Look ahead to see if list continues
                    if i + 1 < n and (
                        (tag == "ul" and re.match(r"^(\s*)[-*]\s+", lines[i + 1]))
                        or (tag == "ol" and re.match(r"^(\s*)\d+\.\s+", lines[i + 1]))
                    ):
                        i += 1
                        continue
                    break
                else:
                    break
            li_html = "".join(f"<li>{it}</li>" for it in items)
            out.append(f"<{tag}{attr}>{li_html}</{tag}>")
            continue

        # Paragraph
        para_lines = [line.strip()]
        i += 1
        while i < n:
            nxt = lines[i]
            if (
                not nxt.strip()
                or nxt.startswith("#")
                or nxt.startswith("```")
                or nxt.lstrip().startswith(">")
                or re.fullmatch(r"-{3,}|\*{3,}", nxt.strip())
                or re.fullmatch(r"!\[([^\]]*)\]\(([^)]+)\)", nxt.strip())
                or re.match(r"^\s*([-*]|\d+\.)\s+", nxt)
                or ("|" in nxt and i + 1 < n and re.match(r"^\s*\|?[\s:-]+\|[\s|:-]*$", lines[i + 1]))
            ):
                break
            para_lines.append(nxt.strip())
            i += 1
        out.append(f'<p>{inline_md(" ".join(para_lines))}</p>')

    return "\n".join(out), toc


def build_sidebar(toc: list[tuple[int, str, str]]) -> str:
    items = []
    in_group = False
    for level, raw_title, slug in toc:
        clean = html.escape(re.sub(r"`([^`]+)`", r"\1", raw_title))
        link = f'<a class="toc-h{level}" href="#{slug}">{clean}</a>'
        if level == 2 and slug != "table-of-contents":
            if in_group:
                items.append("</details>")
            items.append(f'<details><summary>{clean}</summary><a class="toc-h3" href="#{slug}">Open {clean}</a>')
            in_group = True
        else:
            items.append(link)
    if in_group:
        items.append("</details>")
    return "\n".join(items)


def build_html(md_text: str) -> str:
    body_html, toc = render_markdown(md_text)
    sidebar_html = build_sidebar(toc)
    return f"""<!DOCTYPE html>
<html lang="en">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width, initial-scale=1">
<title>Survey and Design — Guide (Dirt Town)</title>
<style>
  :root {{
    --bg-canvas: #f4eee6;
    --bg-paper: #ffffff;
    --bg-sidebar: #2a2018;
    --bg-sidebar-hover: #3a3128;
    --ink: #3a3128;
    --ink-muted: #5b5248;
    --ink-light: #c9bbaa;
    --border: #e4dccf;
    --accent: #f5c400;
    --accent-dark: #994116;
    --accent-soft: #fef3c7;
    --blue: #994116;
    --blue-soft: #f4eee6;
    --code-bg: #2a2018;
    --code-fg: #e4dccf;
    --inline-code-bg: #f4eee6;
    --font-sans: "Segoe UI", -apple-system, BlinkMacSystemFont, "Helvetica Neue", Arial, sans-serif;
    --font-mono: "Cascadia Code", "Consolas", "SFMono-Regular", Menlo, monospace;
  }}

  * {{ box-sizing: border-box; }}
  html {{ scroll-padding-top: 12px; }}
  body {{
    margin: 0;
    font-family: var(--font-sans);
    font-size: 15px;
    line-height: 1.62;
    color: var(--ink);
    background: var(--bg-canvas);
  }}

  /* Layout */
  .layout {{
    display: flex;
    min-height: 100vh;
  }}

  /* Sidebar */
  .sidebar {{
    position: fixed;
    top: 0; left: 0; bottom: 0;
    width: 288px;
    background: var(--bg-sidebar);
    color: #e4dccf;
    display: flex;
    flex-direction: column;
    border-right: 3px solid var(--accent);
    z-index: 20;
  }}
  .sidebar-brand {{
    padding: 18px 18px 14px;
    border-bottom: 1px solid #3a3128;
  }}
  .sidebar-brand .eyebrow {{
    font-family: var(--font-mono);
    font-size: 10px;
    letter-spacing: 0.14em;
    text-transform: uppercase;
    color: var(--accent);
    margin-bottom: 4px;
  }}
  .sidebar-brand .title {{
    font-size: 16px;
    font-weight: 700;
    color: #fff;
    line-height: 1.25;
  }}
  .sidebar-brand .meta {{
    font-family: var(--font-mono);
    font-size: 11px;
    color: var(--ink-light);
    margin-top: 4px;
  }}
  .sidebar-tools {{
    padding: 10px 14px;
    border-bottom: 1px solid #3a3128;
    display: flex;
    gap: 8px;
  }}
  .sidebar-tools input {{
    flex: 1;
    background: #3a3128;
    border: 1px solid #675847;
    color: #fbf8f4;
    border-radius: 4px;
    padding: 6px 9px;
    font-size: 12px;
    font-family: var(--font-sans);
  }}
  .sidebar-tools input::placeholder {{ color: #c9bbaa; }}
  .sidebar-tools button {{
    background: var(--accent);
    color: #2a2018;
    border: none;
    border-radius: 4px;
    padding: 6px 10px;
    font-size: 11px;
    font-weight: 600;
    cursor: pointer;
    white-space: nowrap;
  }}
  .sidebar-tools button:hover {{ background: #ffda54; }}
  .toc-nav {{
    flex: 1;
    overflow-y: auto;
    padding: 10px 10px 24px;
  }}
  .toc-nav a:not([hidden]) {{
    display: block;
    text-decoration: none;
    border-radius: 4px;
    transition: background 0.12s, color 0.12s;
  }}
  .toc-nav summary {{ cursor: pointer; border-radius: 4px; }}
  .toc-nav summary:hover {{ background: var(--bg-sidebar-hover); }}
  .toc-nav summary, .toc-h2 {{
    font-size: 14px;
    font-weight: 600;
    color: #f5efe6;
    padding: 6px 10px;
    margin-top: 6px;
  }}
  .toc-h3 {{
    font-size: 13px;
    color: #f5efe6;
    padding: 3.5px 10px 3.5px 22px;
  }}
  .toc-h4 {{ font-size: 12px; padding: 5px 14px 5px 34px; color: var(--ink-light); }}
  .toc-nav a:hover {{
    background: var(--bg-sidebar-hover);
    color: #fff;
  }}

  /* Main content */
  .main {{
    margin-left: 288px;
    flex: 1;
    padding: 28px 36px 72px;
  }}
  .paper {{
    max-width: 940px;
    margin: 0 auto;
    background: var(--bg-paper);
    border: 1px solid var(--border);
    box-shadow: 0 4px 20px rgba(15, 23, 42, 0.06);
    border-radius: 6px;
    overflow: hidden;
  }}

  /* CAD Cover Banner */
  .cover {{
    background:
      linear-gradient(135deg, rgba(42,32,24,0.97) 0%, rgba(63,45,31,0.95) 100%),
      repeating-linear-gradient(0deg, transparent, transparent 23px, rgba(148,163,184,0.08) 24px),
      repeating-linear-gradient(90deg, transparent, transparent 23px, rgba(148,163,184,0.08) 24px);
    color: #fbf8f4;
    padding: 36px 44px 30px;
    border-bottom: 4px solid var(--accent);
  }}
  .cover-eyebrow {{
    font-family: var(--font-mono);
    font-size: 11px;
    letter-spacing: 0.16em;
    text-transform: uppercase;
    color: var(--accent);
    margin-bottom: 8px;
  }}
  .cover h1 {{
    margin: 0 0 10px;
    font-size: 30px;
    font-weight: 700;
    letter-spacing: -0.02em;
    color: #fff;
  }}
  .cover-sub {{
    margin: 0 0 20px;
    font-size: 15px;
    color: #e2d7c8;
    max-width: 700px;
  }}
  .spec-strip {{
    display: grid;
    grid-template-columns: repeat(3, minmax(0, 1fr));
    gap: 12px;
    border-top: 1px solid rgba(148,163,184,0.22);
    padding-top: 14px;
    font-family: var(--font-mono);
    font-size: 11px;
  }}
  .spec-cell span {{
    display: block;
    color: #c9bbaa;
    font-size: 9.5px;
    text-transform: uppercase;
    letter-spacing: 0.08em;
  }}
  .spec-cell strong {{
    color: #fbf8f4;
    font-weight: 600;
  }}

  /* Article Body */
  .content {{
    padding: 32px 44px 48px;
  }}

  h2.chapter-heading {{
    margin: 40px 0 14px;
    padding: 10px 14px;
    font-size: 21px;
    font-weight: 700;
    color: #2a2018;
    background: #fbf8f4;
    border-left: 4px solid var(--accent);
    border-top: 1px solid var(--border);
    border-bottom: 1px solid var(--border);
    border-right: 1px solid var(--border);
    border-radius: 0 4px 4px 0;
  }}
  h3 {{
    margin: 26px 0 10px;
    font-size: 16.5px;
    font-weight: 700;
    color: #2a2018;
    padding-bottom: 4px;
    border-bottom: 1px solid #e4dccf;
  }}
  h4 {{
    margin: 18px 0 6px;
    font-size: 14.5px;
    font-weight: 700;
    color: var(--blue);
  }}
  p {{ margin: 0 0 12px; }}
  ul, ol {{ margin: 0 0 14px; padding-left: 24px; }}
  li {{ margin-bottom: 5px; }}
  .sub-item {{
    margin-top: 4px;
    margin-left: 12px;
    color: var(--ink-muted);
    font-size: 14px;
  }}
  a {{ color: var(--blue); text-decoration: none; }}
  a:hover {{ text-decoration: underline; }}

  hr.section-rule {{
    border: none;
    border-top: 1px solid var(--border);
    margin: 30px 0;
  }}

  /* Inline code & Keycaps */
  code {{
    font-family: var(--font-mono);
    font-size: 0.87em;
    background: var(--inline-code-bg);
    color: #2a2018;
    padding: 1.5px 5px;
    border-radius: 3px;
    border: 1px solid #dde4ee;
  }}
  kbd {{
    font-family: var(--font-mono);
    font-size: 0.82em;
    font-weight: 600;
    color: #2a2018;
    background: linear-gradient(180deg, #ffffff 0%, #e4dccf 100%);
    border: 1px solid #c9bbaa;
    border-bottom-width: 2px;
    border-radius: 4px;
    padding: 1px 6px;
    white-space: nowrap;
    box-shadow: 0 1px 0 rgba(15,23,42,0.08);
  }}

  /* Code Blocks */
  .code-wrap {{
    margin: 14px 0 18px;
    border-radius: 5px;
    overflow: hidden;
    border: 1px solid #3a3128;
  }}
  .code-lang {{
    background: #3a3128;
    color: #c9bbaa;
    font-family: var(--font-mono);
    font-size: 10px;
    letter-spacing: 0.1em;
    padding: 4px 12px;
    border-bottom: 1px solid #675847;
  }}
  pre {{
    margin: 0;
    padding: 12px 14px;
    background: var(--code-bg);
    color: var(--code-fg);
    overflow-x: auto;
    font-family: var(--font-mono);
    font-size: 12.5px;
    line-height: 1.5;
  }}
  pre code {{
    background: none;
    border: none;
    color: inherit;
    padding: 0;
    font-size: inherit;
  }}

  /* Tables */
  .table-wrap {{
    margin: 14px 0 20px;
    overflow-x: auto;
    border: 1px solid var(--border);
    border-radius: 5px;
  }}
  table {{
    width: 100%;
    border-collapse: collapse;
    font-size: 13.5px;
  }}
  thead th {{
    background: #2a2018;
    color: #fbf8f4;
    font-weight: 600;
    text-align: left;
    padding: 8px 11px;
    border-bottom: 2px solid var(--accent);
    white-space: nowrap;
  }}
  tbody td {{
    padding: 7px 11px;
    border-bottom: 1px solid #e4dccf;
    vertical-align: top;
  }}
  /* Let a shortcut determine the minimum width of its column. */
  tbody td:first-child > strong:only-child {{ overflow-wrap: normal; }}
  :is(#views-and-survey, #picking-a-stake, #editing-sticks, #curves-and-bank, #sharing-and-multiplayer)
    + .table-wrap td:nth-child(2) {{ white-space: nowrap; }}
  tbody tr:nth-child(even) {{ background: #fbf8f4; }}
  tbody tr:last-child td {{ border-bottom: none; }}

  /* Figures (CAD Manual Style) */
  .cad-figure {{
    margin: 18px 0 22px;
    padding: 10px;
    background: #fbf8f4;
    border: 1px solid #e2d7c8;
    border-radius: 5px;
  }}
  .cad-figure img, .cad-figure video {{
    display: block;
    max-width: 100%;
    height: auto;
    margin: 0 auto;
    border: 1px solid #e2d7c8;
    border-radius: 3px;
    background: #2a2018;
  }}
  .cad-figure video {{ width: 100%; }}
  .play-gif {{ display: block; text-align: center; margin-top: 6px; font-weight: 700; }}
  video[poster="images/controller_binding.jpg"] {{ aspect-ratio: 1100 / 420; }}
  @media screen {{ .cad-figure .print-still {{ display: none; }} }}
  .cad-figure figcaption {{
    margin-top: 8px;
    padding-top: 6px;
    border-top: 1px solid #e4dccf;
    font-size: 12.5px;
    color: var(--ink-muted);
    display: flex;
    align-items: baseline;
    gap: 8px;
  }}
  .fig-tag {{
    font-family: var(--font-mono);
    font-size: 11px;
    font-weight: 700;
    color: #fff;
    background: #2a2018;
    padding: 1px 6px;
    border-radius: 3px;
    white-space: nowrap;
  }}

  /* Callouts */
  .callout {{
    margin: 14px 0 18px;
    padding: 12px 16px;
    border-radius: 4px;
    border: 1px solid #e2d7c8;
    border-left: 4px solid var(--blue);
    background: #fbf8f4;
    font-size: 14px;
  }}
  .callout-title {{
    font-family: var(--font-mono);
    font-size: 11px;
    font-weight: 700;
    letter-spacing: 0.08em;
    margin-bottom: 4px;
    color: var(--blue);
  }}
  .callout-warning, .callout-caution {{
    border-left-color: #dc2626;
    background: #fef2f2;
  }}
  .callout-warning .callout-title, .callout-caution .callout-title {{ color: #b91c1c; }}
  .callout-important {{
    border-left-color: var(--accent);
    background: #fffbeb;
  }}
  .callout-important .callout-title {{ color: var(--accent-dark); }}
  .callout-tip {{
    border-left-color: #059669;
    background: #ecfdf5;
  }}
  .callout-tip .callout-title {{ color: #047857; }}
  .callout p:last-child, .callout ul:last-child {{ margin-bottom: 0; }}

  /* Keep comparisons together. Wide warning strips need a full row. */
  .picture-set:has(img:is([src="images/here_cut_en.png"], [src="images/measure_leg.png"],
      [src="images/pads_road_actions.png"], [src="images/notch_warning.png"],
      [src="images/bake_coverage_notice.png"], [src="images/bank_section_advice.png"],
      [src="images/spacing_warning.png"])) {{
    display: grid; gap: 10px; align-items: start; margin-block: 12px;
    grid-template-columns: repeat(2, minmax(0, 1fr)); break-inside: avoid;
    & > figure {{ margin: 0; }}
  }}
  .picture-set:has(img:is([src="images/bake_coverage_notice.png"], [src="images/bank_section_advice.png"],
                          [src="images/spacing_warning.png"])) > figure,
  .picture-set:has(img[src="images/notch_warning.png"]) > figure:first-child {{ grid-column: 1 / -1; }}
  @media screen and (max-width: 650px) {{
    .content .picture-set:has(img) {{ grid-template-columns: minmax(0, 1fr); }}
  }}
  @media screen {{
    .picture-set {{ display: grid; gap: 10px; margin: 18px 0 22px;
      grid-template-columns: repeat(auto-fit, minmax(min(215px, 100%), 1fr)); }}
    .picture-set .cad-figure {{ margin: 0; }}
    .fig-link {{ display: block; cursor: zoom-in; }}
    .picture-set .fig-link::after {{ content: "⤢"; position: absolute; right: 4px; bottom: 4px;
      background: #2a2018; color: white; padding: 1px 7px; border-radius: 3px; }}
    .picture-set .fig-link {{ position: relative; }}
  }}

  /* Lightbox */
  .lightbox {{
    max-width: none; max-height: none; width: 100%; height: 100%; border: 0;
    position: fixed;
    inset: 0;
    background: rgba(15, 23, 42, 0.92);
    z-index: 100;
    align-items: center;
    justify-content: center;
    flex-direction: column;
    padding: 12px;
    cursor: zoom-out;
  }}
  .lightbox[open] {{ display: flex; }}
  .picture-tools {{ display: flex; align-items: center; gap: 10px; color: white;
    flex-wrap: wrap; justify-content: center; cursor: auto; margin-bottom: 10px; }}
  .picture-tools a {{ color: white; }}
  .lightbox button {{ color: white; background: transparent; border: 1px solid var(--ink-light);
    border-radius: 4px; font: inherit; padding: 6px 12px; cursor: pointer; }}
  html:has(.lightbox[open]) {{ overflow: hidden; }}
  .lightbox img {{
    max-width: 94vw;
    max-height: 72dvh; min-height: 0; object-fit: contain;
    border: 2px solid #5b5248;
    border-radius: 4px;
  }}
  .lightbox-cap {{
    overflow: auto; max-width: 90ch;
    color: #e4dccf;
    margin-top: 12px;
    font-size: 13.5px;
    font-family: var(--font-mono);
  }}

  /* Responsive */
  .main, .sidebar-tools input {{ min-width: 0; }}
  .paper {{ overflow-wrap: anywhere; }}
  .sidebar-brand a, .guide-links a {{ color: var(--accent); }}
  .guide-links {{ display: flex; flex-wrap: wrap; gap: 8px 20px; margin-bottom: 18px; font-weight: 600; }}
  @media (max-width: 960px) {{
    .toc-nav {{ flex: none; max-height: 24vh; }}
    .sidebar {{ position: static; width: 100%; height: auto; border-right: none; border-bottom: 3px solid var(--accent); }}
    .layout {{ flex-direction: column; }}
    .main {{ margin-left: 0; padding: 16px; }}
    .cover, .content {{ padding: 22px 20px; }}

  }}

  @media screen and (max-width: 960px) {{ .spec-strip {{ grid-template-columns: 1fr; }} }}
  #table-of-contents {{ margin-top: 0; }}
  #table-of-contents + .table-wrap td:first-child {{ font-weight: 600; width: 24%; }}
  #table-of-contents + .table-wrap td {{ line-height: 1.65; }}
  @media screen and (max-width: 600px) {{
    #table-of-contents + .table-wrap :is(table, tbody, tr, td) {{ display: block; width: auto; }}
    #table-of-contents + .table-wrap thead {{ display: none; }}
    #table-of-contents + .table-wrap td:first-child {{ padding-bottom: 0; border: none; }}
  }}
  .reference summary {{ cursor: pointer; font-weight: 600; padding: .75em 0; }}
  /* Print / PDF */
  @media print {{
    @page {{ size: letter; margin: 0.6in 0.55in; }}
    body {{ background: #fff; font-size: 11pt; line-height: 1.48; }}
    .sidebar, .lightbox, .guide-links, details.reference {{ display: none !important; }}
    .main {{ margin: 0; padding: 0; }}
    .layout {{ display: block; }}
    .table-wrap {{ overflow: visible; }}
    #settings-reference + p + .table-wrap td:first-child {{ overflow-wrap: normal; }}
    thead th {{ white-space: normal; }}
    #settings-reference + p + .table-wrap :is(th, td):nth-child(2) {{ white-space: nowrap; }}
    thead th, tbody td {{ padding: 5px 7px; }}
    table {{ font-size: 12px; }}
    @page {{ @bottom-center {{ content: "Survey and Design  ·  {MOD_VERSION}     /     " counter(page); font: 9pt Arial; color: #5b5248; }} }}
    .paper {{ max-width: none; border: none; box-shadow: none; border-radius: 0; }}
    .cover {{ -webkit-print-color-adjust: exact; print-color-adjust: exact; padding: 24px 28px; }}
    .content {{ padding: 10px 4px; }}
    .cover .spec-strip, .cover-sub {{ display: none; }}
    .cover h1 {{ margin-bottom: 0; }}
    #command-reference ~ .table-wrap :is(th, td) {{ padding-block: 4px; }}
    #table-of-contents {{ page-break-before: auto; break-before: auto; }}
    #table-of-contents + .table-wrap td:first-child {{ padding-left: 38pt; width: 32%; }}
    #table-of-contents + .table-wrap td {{ font-size: 10pt; padding: 5px 7px; line-height: 1.4; }}
    #installation ~ :is(p, ol, ul):not(#quick-start ~ *),
    #multiplayer ~ :is(p, ol, ul):not(#project-files-and-sharing ~ *) {{
      margin-block: 6px; line-height: 1.36;
    }}
    #installation ~ h3:not(#quick-start ~ *) {{ margin-top: 14px; }}
    #install-steps, #f8-debug-dumps-and-bug-reporting,
    #host-and-client-permissions, #automatic-sync-on-steam, #guest-permissions,
    #your-first-level-pad, #on-foot-radial-menu,
    #choose-metric-or-standard-units, #when-it-refuses-nothing-is-planted,
    #remaining-work-and-grade-completion, #solo-machine-controls {{ break-before: page; }}
    #check-a-banked-road-with-a-guest + p {{ break-after: avoid; }}
    #check-a-banked-road-with-a-guest + p + ol {{ break-inside: avoid; }}
    #calibrate-a-vehicle-or-attachment + p,
    #calibrate-a-vehicle-or-attachment + p + ol,
    #calibrate-a-vehicle-or-attachment + p + ol + p,
    :is(#key-card, #change-keys) ~ p:not(#joysticks-and-controllers ~ p) {{
      margin-block: 6px; line-height: 1.37;
    }}
    #ramping-part-of-a-road-ramp, #connect-four-pads, #joysticks-and-controllers {{ break-before: page; }}
    #how-do-i-change-the-height-on-foot, #where-are-the-width-controls,
    #how-do-i-turn-the-lines-into-wooden-stakes, #why-stakes-need-half-a-metre,
    #troubleshooting-and-faq {{ break-before: page; }}
    #connect-four-pads + p + .picture-set {{
      display: grid; grid-template-columns: repeat(2, minmax(0, 1fr)); gap: 10px;
    }}
    #connect-four-pads + p + .picture-set figure {{ margin: 0; }}
    #connect-four-pads + p + .picture-set figure:last-child {{ grid-column: 1 / -1; }}
    #detail-modes-ctrlf2 + p {{ break-after: avoid; }}
    #detail-modes-ctrlf2 + p + .table-wrap {{ break-inside: avoid; }}
    .picture-set:has(img:is([src="images/detail_everything.jpg"], [src="images/add_to_drafts.jpg"])) {{
      display: grid; grid-template-columns: repeat(2, minmax(0, 1fr));
      gap: 10px; break-inside: avoid;
    }}
    .picture-set:has(img:is([src="images/detail_everything.jpg"], [src="images/add_to_drafts.jpg"])) figure {{ margin: 0; }}
    #f8-debug-dumps-and-bug-reporting ~ :is(p, ol, ul):not(#civil-3d-integration ~ *) {{
      font-size: 10.5pt; line-height: 1.36; margin-block: 6px;
    }}
    /* Keep each before/after pair together on letter paper. */
    .picture-set:has(img:is([src="images/report_collapsed.jpg"], [src="images/bake_before.jpg"], [src="images/yard_loop.jpg"], [src="images/wheel_select.jpg"])) {{
      break-inside: avoid;
    }}
    .picture-set:has(img:is([src="images/yard_loop.jpg"], [src="images/wheel_select.jpg"])) img,
    .cad-figure img:is([src="media/width.jpg"], [src="images/road_leg_width.jpg"]) {{
      max-height: 3.7in;
    }}
    /* The chapter already starts a page; a preceding rule can orphan itself. */
    hr.section-rule:has(+ h2.chapter-heading) {{ display: none; }}
    /* Image lightbox links have no PDF purpose and otherwise embed local paths. */
    .cad-figure a.fig-link {{ display: contents; }}
    .cad-figure video, .cad-figure .still-link, .play-gif {{ display: none; }}
    /* A PDF cannot scroll horizontally to reveal the ends of long commands. */
    pre {{ white-space: pre-wrap; overflow-wrap: anywhere; }}
    h2.chapter-heading {{
      page-break-before: always;
      break-before: page;
      -webkit-print-color-adjust: exact;
      print-color-adjust: exact;
      margin-top: 0;
    }}

    h2, h3, h4 {{ page-break-after: avoid; break-after: avoid; }}
    .cad-figure, .callout, .code-wrap, tr {{ page-break-inside: avoid; break-inside: avoid; }}
    .cad-figure img {{ max-height: 4.4in; width: auto; }}
    .cad-figure {{ margin: 12px 0; }}
    #map-settings ~ :is(p, ul, ol):not(#design-tools ~ *) {{
      line-height: 1.34; margin-block: 6px;
    }}
    #make-smaller-height-adjustments + ol {{ break-inside: avoid; }}
    #plant-a-project-pad-as-game-stakes ~ p:has(+ .picture-set, + .cad-figure):not(#before-you-bake ~ *) {{
      break-inside: avoid; break-after: avoid;
    }}
    p:has(+ figure img[src="images/slip_summary_en.png"]) {{ break-after: avoid; break-inside: avoid; }}
    .cad-figure img[src="images/slip_summary_en.png"] {{ max-height: 6.75in; }}
    .picture-set:has(img[src="images/multi_select.jpg"]) {{ break-inside: avoid; }}
    .picture-set:has(img[src="images/multi_select.jpg"]) img {{ max-height: 1.8in; }}
    .cad-figure img[src="images/bake_orange_bend.png"] {{ max-height: 5.25in; }}
    .cad-figure img[src="images/spacing_locator.png"] {{ max-height: 3.55in; }}
    .picture-set:has(img[src="images/bake_before.jpg"]) img {{ max-height: 3.2in; }}

    thead th {{ -webkit-print-color-adjust: exact; print-color-adjust: exact; }}
    .fig-tag {{ -webkit-print-color-adjust: exact; print-color-adjust: exact; }}
    a {{ color: inherit; text-decoration: none; }}
  }}
</style>
</head>
<body>
<div class="layout">
  <aside class="sidebar">
    <div class="sidebar-brand">
      <div class="eyebrow">Dirt Town mod guide</div>
      <div class="title"><a href="index.html">&larr; Survey and Design</a></div>
      <div class="meta">v{MOD_VERSION} &middot; Build 8bc760ee0dcf</div>
    </div>
    <div class="sidebar-tools">
      <input id="tocFilter" type="search" placeholder="Filter sections..." aria-label="Filter sections">
      <button type="button" onclick="window.print()">Print / PDF</button>
    </div>
    <nav class="toc-nav" id="tocNav" aria-label="Guide sections">
      {sidebar_html}
    </nav>
  </aside>

  <main class="main">
    <article class="paper">
      <header class="cover">
        <div class="cover-eyebrow">Dirt Town &nbsp; / &nbsp; Player guide</div>
        <h1>Survey and Design — Guide</h1>
        <p class="cover-sub">
          Draw a road and walk the grade. Follow it with your dozer or plant stakes for the crew.
        </p>
        <nav class="guide-links" aria-label="Start here">
          <a href="#installation">Install</a>
          <a href="quick-start.html">Quick start with GIFs</a>
          <a href="#keys">Keys</a>
          <a href="#design-tools">Tools</a>
          <a href="#how-to-examples">Examples</a>
        </nav>
        <div class="spec-strip">
          <div class="spec-cell"><span>S&amp;D version</span><strong>{MOD_VERSION}</strong></div>
          <div class="spec-cell"><span>Game Build</span><strong>Dirt Town 0.2.0 (8bc760ee0dcf)</strong></div>
          <div class="spec-cell"><span>Editions</span><strong>Standalone · Complete with Mod Loader</strong></div>
        </div>
      </header>
      <div class="content">
        {body_html}
      </div>
    </article>
  </main>
</div>

<dialog class="lightbox" id="lightbox" aria-label="Guide illustration" aria-describedby="lbCap">
  <div class="picture-tools">
    <button type="button" data-back aria-label="Previous picture">←</button>
    <span data-position></span>
    <button type="button" data-forward aria-label="Next picture">→</button>
    <a id="lbOriginal" target="_blank" rel="noopener">Original</a>
    <button autofocus type="button" id="lbClose">Close</button>
  </div>
  <img id="lbImg" alt="">
  <div class="lightbox-cap" id="lbCap" aria-live="polite"></div>
</dialog>

<script src="pictures.js"></script>
<script>
  const lightbox = document.getElementById('lightbox');
  document.getElementById('lbClose').onclick = () => lightbox.close();
  lightbox.onclick = e => {{
    if (e.target === lightbox || e.target.id === 'lbImg') lightbox.close();
  }};
  const filter = document.getElementById('tocFilter');
  const groups = document.querySelectorAll('#tocNav details');
  function showChapter() {{
    const heading = document.getElementById(location.hash.slice(1))?.closest('h2,h3,h4,h5');
    if (!heading || filter.value.trim()) return;
    const group = document.querySelector('#tocNav a[href="#' + heading.id + '"]')?.closest('details');
    if (group) group.open = true;
  }}
  window.addEventListener('hashchange', showChapter);
  showChapter();
  filter.addEventListener('input', () => {{
    const q = filter.value.trim().toLowerCase();
    for (const group of groups) {{
      const chapterMatches = group.querySelector('summary').textContent.toLowerCase().includes(q);
      for (const link of group.querySelectorAll('a')) {{
        link.hidden = !chapterMatches && !link.textContent.toLowerCase().includes(q);
      }}
      group.hidden = !group.querySelector('a:not([hidden])');
      group.open = !!q && !group.hidden;
    }}
    if (!q) showChapter();
  }});
  // Consecutive stills form a set. Print keeps every figure visible.
  const isStill = el => el?.matches('figure') && el.querySelector('.fig-link');
  document.querySelectorAll('.fig-link').forEach(link => {{
    const first = link.closest('figure');
    if (first.closest('.picture-set') || !isStill(first.nextElementSibling)) return;
    const set = document.createElement('div');
    set.className = 'picture-set';
    first.before(set);
    while (isStill(set.nextElementSibling)) {{
      set.append(set.nextElementSibling);
    }}
  }});
  bindPictures(lightbox, '.fig-link', link => link.closest('.picture-set') || link, link => {{
    const img = document.getElementById('lbImg');
    img.src = link.href;
    img.alt = link.dataset.caption;
    document.getElementById('lbOriginal').href = link.href;
    document.getElementById('lbCap').textContent =
      'FIG. ' + link.dataset.fig.padStart(2, '0') + ' — ' + img.alt;
  }});
</script>
</body>
</html>
"""


def index_pdf(md_text: str, pdf_path: pathlib.Path, *, number_contents: bool = True) -> None:
    """Use Edge's actual link destinations so page numbers follow the print layout."""
    try:
        import pymupdf
    except ImportError:
        print("Using the linked contents only. Install pymupdf for page numbers and bookmarks.")
        return

    _, headings = render_markdown(md_text)
    with pymupdf.open(pdf_path) as pdf:
        # Chromium percent-encodes non-ASCII heading IDs in named destinations.
        destinations = {unquote(key): dest for key, dest in pdf.resolve_names().items()}
        outline = []
        chapters = set()
        for level, title, slug in headings:
            if number_contents and level == 2:
                chapters.add(slug)
            dest = destinations.get(slug)
            if not dest or dest["page"] < 0 or "to" not in dest:
                continue
            page = dest["page"]
            top = pdf[page].rect.height - dest["to"][1]
            depth = min(level - 1, outline[-1][0] + 1 if outline else 1)
            outline.append([depth, title.replace("`", ""), page + 1, max(0, top - 10)])
        if outline:
            pdf.set_toc(outline, collapse=1)

        cover = pdf[0]
        # Ignore chapter shortcuts in the introduction above the printed table.
        contents = destinations.get("table-of-contents")
        table_top = cover.rect.height - contents["to"][1] if contents and "to" in contents else 0
        for link in cover.get_links() if chapters else ():
            if link["from"].y0 < table_top:
                continue
            slug = link.get("nameddest")
            if slug in chapters and link.get("page", -1) >= 0:
                # First-column print padding leaves a gutter for the section page.
                box = link["from"]
                cover.insert_text((box.x0 - 32, box.y1 - 2.5), f'p. {link["page"] + 1}',
                                  fontsize=9, fontname="hebo", color=(0.6, 0.25, 0.09))
                chapters.remove(slug)  # a wrapped link can span two rectangles
        pdf.saveIncr()


def remove_profile(folder):
    """Each browser profile is about 50 MB. Edge's child processes can hold it briefly after the PDF is done."""
    for _ in range(20):
        shutil.rmtree(folder, ignore_errors=True)
        if not pathlib.Path(folder).exists():
            return
        time.sleep(0.5)
    print("Could not remove the temporary browser profile:", folder)


def main() -> int:
    md_text = MD_PATH.read_text(encoding="utf-8")
    html_out = build_html(md_text)
    HTML_PATH.write_text(html_out, encoding="utf-8")
    print(f"Wrote {HTML_PATH} ({len(html_out):,} bytes)")

    if "--html-only" in sys.argv:
        return 0

    if render_pdf(HTML_PATH, PDF_PATH):
        return 1
    index_pdf(md_text, PDF_PATH)
    return 0


def render_pdf(html_path: pathlib.Path, pdf_path: pathlib.Path) -> int:
    """Print a local guide using a dedicated browser profile."""
    if pdf_path.exists():
        pdf_path.unlink()  # never leave a stale PDF for package.bat to ship
    edge = pathlib.Path(r"C:\Program Files (x86)\Microsoft\Edge\Application\msedge.exe")
    if not edge.exists():
        edge = pathlib.Path(r"C:\Program Files\Google\Chrome\Application\chrome.exe")
    if edge.exists():
        url = html_path.resolve().as_uri()
        profile = tempfile.mkdtemp(prefix="guide_pdf_")
        cmd = [
            str(edge),
            "--headless=new",
            "--disable-gpu",
            "--no-pdf-header-footer",
            # own profile: with the user's Edge open, headless on the default profile exits 0 and writes nothing
            f"--user-data-dir={profile}",
            f"--print-to-pdf={pdf_path}",
            url,
        ]
        try:
            res = subprocess.run(cmd, capture_output=True, text=True, timeout=90)
            # msedge.exe can hand off to a child and exit before the PDF is written: wait for it
            for _ in range(120):
                if pdf_path.exists() and pdf_path.stat().st_size > 0:
                    break
                time.sleep(0.5)
        finally:
            remove_profile(profile)
        if res.returncode == 0 and pdf_path.exists():
            print(f"Wrote {pdf_path} ({pdf_path.stat().st_size:,} bytes)")
        else:
            print("PDF render failed:", res.returncode, res.stderr[:400])
            return 1
    else:
        print("No headless Edge/Chrome found; skipped PDF export.")
        return 1
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
