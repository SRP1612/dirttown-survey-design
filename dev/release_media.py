"""Offline Nexus gallery selection, review and staging. No private capture paths."""
from dataclasses import dataclass
from hashlib import sha256
from html import escape
from pathlib import Path
import re
import tomllib

import release_policy as policy


@dataclass(frozen=True)
class Picture:
    source: Path
    target: str
    caption: str


@dataclass(frozen=True)
class Gallery:
    version: str
    pictures: list[Picture]
    thumbnail: int
    fingerprint: str
    preserve_art: bool = False

    def preview(self):
        def figure(pic, label):
            url = "../../../docs/images/" + pic.source.name
            return (f'<figure><a href="{url}"><img src="{url}" alt="{escape(pic.caption)}"></a>'
                    f'<figcaption><b>{label}</b> · {escape(pic.caption)}</figcaption></figure>')

        gallery = self.pictures
        if self.preserve_art:
            artwork = "<p>Express · Keep the live Nexus header and main image unchanged.</p>"
        else:
            gallery, main, header = gallery[:-2], gallery[-2], gallery[-1]
            artwork = figure(header, "Wide header") + figure(main, "Main image")
        cards = [figure(pic, f"{i:02}" + (" · Thumbnail" if i == self.thumbnail else ""))
                 for i, pic in enumerate(gallery, 1)]
        return (f'<section class="photos"><h2>Gallery · {self.version}</h2>'
                f'{artwork}'
                '<div style="display:grid;grid-template-columns:repeat(auto-fit,minmax(min(100%,320px),1fr));gap:18px">'
                + "".join(cards) + '</div><h2>Listing preview</h2></section>')

    def stage(self):
        folder = policy.ROOT.parent / "Nexus Upload" / self.version
        expected = {folder / p.target: p.source for p in self.pictures}
        # Validate the entire destination before writing. Never replace another review's files.
        for path in [folder, folder / "Main and header", *expected]:
            if path.resolve() != path.absolute():
                raise ValueError(f"Unexpected redirected gallery path: {path}")
        for path in folder.rglob("*"):
            if path.is_file() and (path not in expected or path.read_bytes() != expected[path].read_bytes()):
                raise ValueError(f"Preserve the previous draft outside the upload folder before restaging: {path}")
        for path, source in expected.items():
            path.parent.mkdir(parents=True, exist_ok=True)
            if not path.exists():
                with path.open("xb") as out:
                    out.write(source.read_bytes())
        return folder


def gallery(version, description, *, preserve_art=False):
    policy.parts(version)
    path = policy.ROOT / "dev/nexus" / f"gallery-{version}.toml"
    if not path.is_file():
        raise ValueError(f"Prepare {path.name} for this Nexus release. See dev/RELEASING.md.")
    selection = path.read_text("utf8")
    cfg = tomllib.loads(selection)
    rows, thumb = cfg.get("image"), cfg.get("thumbnail")
    if not isinstance(rows, list) or type(thumb) is not int or not 1 <= thumb <= len(rows):
        raise ValueError("Select a numbered gallery thumbnail and at least one captioned image")
    images = policy.ROOT / "docs/images"
    digest = sha256(description.encode("utf8"))
    if preserve_art:
        digest.update(b"express:preserve-art")
    digest.update(selection.encode("utf8"))

    def source(name, folder=images):
        if not isinstance(name, str) or not re.fullmatch(r"[\w-]+\.(?:jpe?g|png|gif|webp)", name, re.I):
            raise ValueError(f"Use a filename from docs/{folder.name}: {name!r}")
        file = folder / name
        if not file.is_file() or file.resolve().parent != folder.resolve() or not file.stat().st_size:
            raise ValueError(f"Missing or invalid promotional image: {name}")
        fingerprint = sha256(file.read_bytes()).digest()
        digest.update(fingerprint)
        return file, fingerprint

    pictures, seen = [], set()
    for i, row in enumerate(rows, 1):
        if not isinstance(row, dict) or not isinstance(row.get("caption"), str) or not row["caption"].strip():
            raise ValueError(f"Missing gallery caption for slot {i}")
        file, fingerprint = source(row.get("file"))
        if preserve_art and file.name.lower() in ("hero_main.jpg", "header_1300x372.jpg"):
            raise ValueError("Express keeps the live main image and header out of gallery uploads")
        if fingerprint in seen:
            raise ValueError(f"Duplicate gallery image: {file.name}")
        seen.add(fingerprint)
        pictures.append(Picture(file, f"{i:02}-{file.name}", row["caption"].strip()))
    if not preserve_art:
        for name in ("hero_main.jpg", "header_1300x372.jpg"):
            file, _ = source(name)
            pictures.append(Picture(file, "Main and header/" + name, name))
    inline = re.findall(r"\[img\](.*?)\[/img\]", description, re.I)
    if not inline:
        raise ValueError("Include reviewed inline images in the Nexus description")
    site = "https://srp1612.github.io/dirttown-survey-design/"
    for url in inline:
        if url.startswith(site + "images/"):
            source(url.removeprefix(site + "images/"))
        elif clip := re.fullmatch(re.escape(site) + r"media/(start-[a-z-]+\.gif)", url):
            source(clip[1], policy.ROOT / "docs/media")
        else:
            raise ValueError(f"Expected a site image in the Nexus description: {url}")
    return Gallery(version, pictures, thumb, digest.hexdigest()[:16], preserve_art)
