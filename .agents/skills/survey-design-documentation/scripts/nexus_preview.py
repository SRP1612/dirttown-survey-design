"""Render the current Nexus packet for local review. No network or publishing."""
from html import escape, unescape
from pathlib import Path
import re
import sys
from urllib.parse import unquote, urlsplit

ROOT = Path(__file__).resolve().parents[4]
DOCS = ROOT / "docs"
SITE = "https://srp1612.github.io/dirttown-survey-design/"
sys.path.insert(0, str(ROOT / "dev"))
import nexus


def link(url, *, image=False):
    if not url.startswith(SITE):
        if image or not url.startswith("https://"):
            raise ValueError(f"Expected a site image or HTTPS link: {url}")
        return escape(url)
    parts = urlsplit(url[len(SITE):])
    path = (DOCS / (unquote(parts.path) or "index.html")).resolve()
    if not path.is_relative_to(DOCS) or not path.is_file():
        raise ValueError(f"Missing local asset: {url}")
    if parts.fragment and f'id="{unquote(parts.fragment)}"' not in path.read_text(encoding="utf8"):
        raise ValueError(f"Missing anchor: {url}")
    return escape("../../../docs/" + path.relative_to(DOCS).as_posix()
                  + ("#" + parts.fragment if parts.fragment else ""))


def render(source, version):
    """Support the line-based BBCode used in dev/nexus/description.bbcode."""
    rows = [f"""<!doctype html><html lang="en"><meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1">
<title>Survey To Design · Nexus draft</title>
<style>
body{{background:#16181a;color:#e7e6e3;max-width:850px;margin:auto;padding:5vw;font:17px/1.58 system-ui}}
header,a{{color:#ffb36e}}header{{font-size:.8rem;letter-spacing:.15em;font-weight:700}}
h1,h2{{line-height:1.15;color:white}}h2{{margin-top:2em;border-top:1px solid #464749;padding-top:1em}}
img{{display:block;max-width:100%;max-height:580px;margin:1.8em auto 0;border-radius:5px}}
a:has(img)+p{{margin:.45em 0 2em;color:#c1c3c5;font-size:.94em;text-align:center}}li{{padding-bottom:10px}}
</style><header>LOCAL NEXUS DRAFT · {escape(version)}</header><main>"""]
    listing = None
    spoiler = False
    for line in map(str.strip, source.splitlines()):
        if not line:
            continue
        if line == "[spoiler]" and not spoiler and not listing:
            rows.append("<details><summary>Show demos</summary>")
            spoiler = True
            continue
        if line == "[/spoiler]" and spoiler and not listing:
            rows.append("</details>")
            spoiler = False
            continue
        if video := re.fullmatch(r"\[youtube\]([A-Za-z0-9_-]{11})\[/youtube\]", line):
            rows.append(f'<p><a href="https://www.youtube.com/watch?v={video[1]}">Watch on YouTube</a></p>')
            continue
        if line in ("[list]", "[list=1]") and not listing:
            listing = "ol" if line == "[list=1]" else "ul"
            rows.append(f"<{listing}>")
            continue
        if line == "[/list]" and listing:
            rows.append(f"</{listing}>")
            listing = None
            continue
        if photo := re.fullmatch(r"\[img\](.+?)\[/img\]", line):
            url = link(photo[1], image=True)
            rows.append(f'<a href="{url}"><img src="{url}" alt="Open full-size playtest photo"></a>')
            continue
        tag = "p"
        if heading := re.fullmatch(r"\[size=([45])\](.+)\[/size\]", line):
            tag = "h1" if heading[1] == "5" else "h2"
            line = heading[2]
        elif listing and line.startswith("[*]") and line.endswith("[/*]"):
            tag, line = "li", line[3:-4]
        body = re.sub(r"\[url=([^\]]+)\]", lambda m: f'<a href="{link(unescape(m[1]))}">', escape(line))
        body = body.replace("[/url]", "</a>")
        for code, html in (("b", "strong"), ("i", "em")):
            body = body.replace(f"[{code}]", f"<{html}>").replace(f"[/{code}]", f"</{html}>")
        if re.search(r"\[/?[a-zA-Z*]", body):
            raise ValueError(f"Unsupported BBCode: {line}")
        rows.append(f"<{tag}>{body}</{tag}>")
    if listing:
        raise ValueError("Unclosed list")
    if spoiler:
        raise ValueError("Unclosed spoiler")
    return "\n".join(rows + ["</main></html>"])


def main():
    version = nexus.mod_version()
    folder = ROOT / "dist" / f"release-{version}" / "publishing"
    packet = folder / "nexus-description.bbcode"
    source, _ = nexus.page_text(nexus.load_cfg(), version)
    if not packet.is_file() or packet.read_text(encoding="utf-8-sig").strip() != source.strip():
        raise SystemExit(r"Missing or stale Nexus packet. Run .\release.bat preview first.")
    page = render(source, version)
    stage = "--stage" in sys.argv[1:]
    if stage or (ROOT / "dev/nexus" / f"gallery-{version}.toml").is_file():
        import release_media
        import release_policy
        gallery = release_media.gallery(version, source, preserve_art=release_policy.load(version).express)
        page = page.replace("<main>", "<main>" + gallery.preview(), 1)
        if stage:
            print(gallery.stage())
    output = folder / "nexus-preview.html"
    output.write_text(page, encoding="utf8")
    print(output)


if __name__ == "__main__":
    try:
        main()
    except (OSError, ValueError, nexus.NexusError) as error:
        raise SystemExit(f"Nexus preview stopped: {error}") from None
