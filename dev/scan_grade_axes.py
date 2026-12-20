"""Read a vehicle TOML and optional F8 ZIPs. Observations are estimates, never control permissions."""
import argparse
import hashlib
import json
import math
from pathlib import Path
import re
import tomllib
import zipfile


def relative(parent, child):
    # Dirt Town dumps store body quaternions as x,y,z,w. Remove chassis motion.
    x, y, z, w = parent
    a, b, c, d = child
    return (w*a-x*d-y*c+z*b, w*b+x*c-y*d-z*a, w*c-x*b+y*a-z*d, w*d+x*a+y*b+z*c)


def angles(joint, rotations, joints):
    """Only decompose known joint conventions. Leave other axes unmeasured."""
    parent = joint["parent"]
    name = joint["name"]
    if joint["kind"] == "hinge":
        *v, w = relative(rotations[parent], rotations[joint["child"]])
        axis = joint["axis"]
        along = sum(a*b for a, b in zip(v, axis))
        if math.dist(v, [along*a for a in axis]) > .01:
            return {}
        return {name: math.remainder(math.degrees(2*math.atan2(along, w)), 360)}
    if joint["kind"] != "gimbal":
        return {}
    axes = joint["axes"]
    # K11 and D11 cancel the lift hinge with a linked level axis.
    if axes[0].get("set"):
        link = joints.get(axes[0].get("reads"))
        if not link or link["child"] != parent or link.get("axis") != [-1, 0, 0] or axes[0]["axis"] != [1, 0, 0]:
            return {}
        parent, axes = link["parent"], axes[1:]
    if len(axes) == 1:
        axis = axes[0]
        return angles(dict(kind="hinge", name=name+"."+axis["name"], parent=parent,
                           child=joint["child"], axis=axis["axis"]), rotations, joints)
    if [a["axis"] for a in axes] != [[0, 1, 0], [0, 0, -1], [-1, 0, 0]]:
        return {}
    x, y, z, w = relative(rotations[parent], rotations[joint["child"]])
    roll = 2*(x*y+z*w)
    if abs(roll) >= .99999:
        return {}
    values = (math.atan2(2*(y*w-x*z), 1-2*(y*y+z*z)), -math.asin(roll),
              -math.atan2(2*(x*w-z*y), 1-2*(x*x+z*z)))
    return {name+"."+a["name"]: math.degrees(v) for a, v in zip(axes, values)}


def seated_pose(dump, machine, bodies, manifest):
    with zipfile.ZipFile(dump) as z:
        def read(name):
            if z.getinfo(name).file_size > 32 << 20:
                raise ValueError(f"{dump.name} {name} exceeds 32 MiB")
            return z.read(name).decode("utf-8", "replace").replace("\r", "")

        pattern = r"machine \d+ (?:delivered_)?"+re.escape(machine)+r"\]\n"
        matches = [s for s in re.split(r"(?m)^\[", read("state.txt"))
                   if re.match(pattern, s) and "\nseated 1\n" in s]
        if not matches:
            return None
        loaded = re.findall(r"(?m)^mod: loaded '([^']+)' (\S+) from ", read("log.txt"))
        if len(matches) != 1 or {v for mod, v in loaded if mod == manifest["id"]} != {str(manifest["version"])}:
            raise ValueError(f"Ambiguous seat or unconfirmed mod version in {dump.name}")
        carries = re.search(r"(?m)^carries (?:\d+ )?(\S+)", matches[0])
    pose = {}
    for i, fields in re.findall(r"(?m)^body (\d+) .*? rotation (.*?) velocity ", matches[0]):
        q = tuple(map(float, fields.split()))
        if len(q) != 4 or not .99 < math.hypot(*q) < 1.01:
            raise ValueError(f"Invalid rotation in {dump.name}")
        pose[int(i)] = tuple(a/math.hypot(*q) for a in q)
    if set(pose) != set(range(len(bodies))):
        raise ValueError(f"Body layout mismatch in {dump.name}")
    return {b["name"]: pose[i] for i, b in enumerate(bodies)}, carries[1] if carries else "unknown"


def scan(path, dumps):
    data = path.read_bytes()
    spec = tomllib.loads(data.decode("utf-8-sig"))
    manifest = tomllib.loads(path.with_name("mod.toml").read_text("utf-8-sig"))
    machine, = [item["id"] for item in manifest["item"] if item.get("file") == path.name]
    hold, = spec["grade_hold"]
    joints = {j["name"]: j for j in spec["joint"]}
    rams = {r["joint"]: r.get("ask", "").removesuffix(".value") for r in spec.get("ram", [])}
    rows = {}
    for name, joint in joints.items():
        for a in joint.get("axes", [joint]):
            key = name if a is joint else name+"."+a["name"]
            if key not in rams:
                continue
            unit = "m" if joint["kind"] == "slider" else "deg"
            suffix = "" if unit == "m" else "_deg"
            rows[key] = dict(lever=rams[key], unit=unit,
                             declared=[a.get("min"+suffix), a.get("max"+suffix)], observed=None)
    samples = {}
    attachments = set()
    for dump in dumps:
        seated = seated_pose(dump, machine, spec["body"], manifest)
        if not seated:
            continue
        pose, attachment = seated
        attachments.add(attachment)
        if len(attachments) > 1:
            raise ValueError("Scan each attachment separately")
        values = {}
        for joint in joints.values():
            for key, value in angles(joint, pose, joints).items():
                if key in rows:
                    values[key] = round(value, 2)
        samples[dump.name] = values
    for key, row in rows.items():
        seen = [s[key] for s in samples.values() if key in s]
        if seen:
            row["observed"] = [min(seen), max(seen)]
    return dict(machine=machine, mod=manifest["id"], version=manifest.get("version"),
                definition_sha256=hashlib.sha256(data).hexdigest(), edge=hold.get("edge"),
                attachment=next(iter(attachments), None), axes=rows, samples=samples)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("definition", type=Path, help="vehicle TOML beside its mod.toml")
    parser.add_argument("dumps", type=Path, nargs="*", help="F8 ZIPs from the same vehicle version")
    args = parser.parse_args()
    print(json.dumps(scan(args.definition, args.dumps), indent=2, allow_nan=False))
