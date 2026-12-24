"""Build the optional Simplified Chinese guide, independently of game packages.

From the repository root: uv run --with pymupdf docs/build_zh_guide.py
"""
from html import escape
from pathlib import Path
import re
import sys
import tempfile
import zipfile

DOCS = Path(__file__).resolve().parent
OUTPUT = DOCS.parent / "dist/preview/guides"
SOURCE = DOCS / "GUIDE.zh-CN.md"
sys.path.insert(0, str(DOCS))
sys.path.insert(0, str(DOCS.parent / "dev"))
import build_manual
import translation_review


def guide_html(source: str) -> str:
    body, _ = build_manual.render_markdown(source)
    title = escape(source.splitlines()[0].removeprefix("# "))
    return """<!doctype html>
<html lang="zh-CN"><meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1">
<title>""" + title + """</title>
<style>
body {font: 16px/1.8 "Microsoft YaHei", "PingFang SC", sans-serif; color:#302820;
      margin:0 auto; max-width:48rem; padding:1.5rem; overflow-wrap:anywhere}
h1 {font-size:1.55em; background:#38291f; color:white; padding:.65em; border-bottom:4px solid #f6c432}
h2 {font-size:1.35em; margin-top:2em; padding-left:.65em; border-left:4px solid #bd480d; background:#f9f5ee}
h3 {font-size:1.1em; color:#963909}
a {color:#923608; text-underline-offset:.22em}
li {margin:.45em 0}
ul, ol {padding-left:1.6em}
table {border-collapse:collapse; width:100%; font-size:.95em}
th, td {padding:.42em .75em; text-align:left; border:1px solid #e6ded1}
th {background:#392d24; color:white}
tr:nth-child(even), code, kbd {background:#faf6f0}
figure {margin:1em auto; padding:.65em; text-align:center; background:#fcfaf6}
img {max-width:100%; height:auto}
figcaption {font-size:.9em; color:#554337}
.fig-tag {font-weight:bold; margin-right:.5em}
@media print {
  @page {size:letter; margin:16mm;
    @bottom-center {content:"Survey and Design    /    " counter(page); font:9pt Arial; color:#594736}}
  body {padding:0; font-size:11pt; line-height:1.6; print-color-adjust:exact; -webkit-print-color-adjust:exact}
  h1, h2 {margin:0 0 .6em}
  h2:not(:first-of-type) {break-before:page}
  h3 {margin:1em 0 .4em}
  p {margin:.55em 0}
  figure, table {break-inside:avoid}
  .fig-link {display:contents}
  img {max-height:5.8in}
  img[src="images/selection_folded_zh.png"] {max-height:2.35in}
  img[src="images/section_two_roads.png"] {max-height:1.36in}
  figure:has(img[src*="section_"]) {margin:.45em 0; padding:.35em}
}
</style>
<main><h1>""" + title + "</h1>\n" + body.replace('class="fig-tag">FIG. ', 'class="fig-tag">图 ') + "\n</main></html>\n"


def inputs(version: str | None = None) -> tuple[str, dict[str, bytes]]:
    """Use the same sources for packaging and independent content checks."""
    source = SOURCE.read_text(encoding="utf-8")
    if version:
        heading, body = source.split("\n", 1)
        source = f"{heading} · {version}\n{body}"
    html = guide_html(source)
    files = {"GUIDE.zh-CN.html": html.encode("utf-8"),
             "zh-CN-review.html": translation_review.render().encode("utf-8")}
    for image in set(re.findall(r'<img src="(images/[^"]+)"', html)):
        if not re.fullmatch(r"images/[\w.-]+\.(?:png|jpg)", image):
            raise ValueError(f"Unexpected guide image: {image}")
        files[image] = (DOCS / image).read_bytes()
    return source, files


def write_archive(archive: Path, version: str | None = None) -> None:
    source, files = inputs(version)
    archive.parent.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(dir=archive.parent) as tmp:
        folder = Path(tmp)
        page = folder / "GUIDE.zh-CN.html"
        pdf = page.with_suffix(".pdf")
        (folder / "images").mkdir()
        for name, data in files.items():
            (folder / name).write_bytes(data)
        if build_manual.render_pdf(page, pdf):
            raise ValueError("Could not render the Simplified Chinese guide")
        build_manual.index_pdf(source, pdf, number_contents=False)
        with zipfile.ZipFile(folder / archive.name, "w", zipfile.ZIP_DEFLATED) as out:
            for name in sorted(files):
                out.write(folder / name, name)
            out.write(pdf, pdf.name)
        if version is None:
            pdf.replace(archive.parent / pdf.name)
        (folder / archive.name).replace(archive)


def main() -> int:
    archive = OUTPUT / "Survey-and-Design-zh-CN.zip"
    write_archive(archive)
    print(f"Wrote {archive}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
