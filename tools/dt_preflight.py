import argparse
import contextlib
import io
import json
import math
import os
import re
import sys
import xml.etree.ElementTree as ET

# -I excludes this directory, and importing must not create __pycache__.
sys.dont_write_bytecode = True
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import dt_sticks as S


def _spacing_cell(value):
    scaled = value * 2
    if math.isfinite(scaled):
        return math.floor(scaled)
    numerator, denominator = value.as_integer_ratio()
    return (numerator * 2) // denominator


def spacing_pairs(pts, new_count):
    """Return close/duplicate counts and the first five pairs in input order."""
    cells = {}
    for i, (_, x, z) in enumerate(pts):
        if math.isfinite(x) and math.isfinite(z):
            cell = (_spacing_cell(x), _spacing_cell(z))
            cells.setdefault(cell, []).append(i)
    close = duplicate = 0
    first = []
    for i, a in enumerate(pts[:new_count]):
        if not (math.isfinite(a[1]) and math.isfinite(a[2])):
            continue
        x, z = _spacing_cell(a[1]), _spacing_cell(a[2])
        early = []
        for dx in (-1, 0, 1):
            for dz in (-1, 0, 1):
                for j in cells.get((x + dx, z + dz), ()):
                    if j <= i:
                        continue
                    b = pts[j]
                    d = math.hypot(a[1] - b[1], a[2] - b[2])
                    if d < .5:
                        close += 1
                        if len(first) < 5:
                            early.append((j, d))
                    if d == 0:
                        duplicate += 1
        if len(first) < 5:
            for j, d in sorted(early)[:5 - len(first)]:
                first.append((i, j, d))
    return close, duplicate, first


def preflight(path, origin=(0, 0), save=None, extent=None, keep=False):
    result = {'file': path, 'bounds': None, 'colours': {}, 'findings': [], 'needs': []}
    findings = result['findings']
    def add(level, check, applies, message):
        findings.append(dict(level=level, check=check, applies=applies, message=message))
    def tag(e):
        return e.tag.rsplit('}', 1)[-1]
    try:
        if path.lower().endswith('.xml'):
            root = ET.parse(path).getroot()
            features = [e for e in root.iter() if tag(e) == 'PlanFeature']
            if len(features) > 8:
                add('warning', 'feature-count', 'both', '%d feature lines for 8 colours; Inner pad lines may share their pad.' % len(features))
            for feature in features:
                name = feature.get('name', '')
                colour, _ = S.name_to_area(name)
                if not colour:
                    add('warning', 'mapping', 'python', '%r has no colour and is skipped by Python; the in-game design view can still display it.' % name)
                for e in feature.iter():
                    t = tag(e).lower()
                    if t == 'pntlist3d':
                        try:
                            values = [float(v) for v in (e.text or '').split()]
                            coords = [(values[i], values[i + 1]) for i in range(0, len(values) - 2, 3)]
                            if len(values) % 3:
                                add('warning', 'missing-elevation', 'both', '%r: incomplete PntList3D coordinate triple.' % name)
                            if len(coords) > len(set(coords)):
                                add('warning', 'duplicate', 'both', '%r: repeated coordinates in PntList3D (a closing point may be intentional).' % name)
                        except ValueError:
                            pass
                    if t == 'curve':
                        add('warning', 'curve', 'both', '%r: curve is approximated by chords; verify the result.' % name)
                    elif t in ('spiral', 'breakline', 'breaklines', 'arc'):
                        add('warning', 'unsupported-geometry', 'both', '%r: <%s> is not handled as a feature-line segment.' % (name, tag(e)))
            if any(tag(e).lower() in ('breakline', 'breaklines', 'spiral', 'arc') for e in root.iter() if not any(e in list(f.iter()) for f in features)):
                add('warning', 'unsupported-geometry', 'both', 'Breaklines, spirals or arcs outside feature lines are not imported as sticks.')
        if path.lower().endswith('.dtdesign'):
            rows = []
            for n, line in enumerate(S.read_text(path).splitlines(), 1):
                line = line.strip()
                match = re.match(r'# Survey and Design design v(\d+)', line)
                if match and int(match.group(1)) > 3:
                    raise ValueError('newer .dtdesign version')
                if not line or line.startswith('#') or ',' not in line:
                    continue
                v = [x.strip() for x in line.split(',')]
                if v[0].lower() in ('colour', 'color'):
                    continue
                if not 5 <= len(v) <= 8:
                    raise ValueError('line %d: expected colour,mode,x,z,y' % n)
                rows.append((n, dict(colour=v[0].lower(), mode=v[1].lower(), x=v[2], z=v[3], elev=v[4])))
            add('info', 'format', 'python', '.dtdesign is an in-game share format; dt_sticks.py does not import it directly.')
        else:
            with contextlib.redirect_stdout(io.StringIO()):
                rows = S.read_design(path, origin)
        if not rows:
            raise ValueError('no sticks found')
        S.check_coords(rows)
        grouped = {}
        for n, row in rows:
            c = row['colour']
            if c not in S.COLOURS:
                raise ValueError('line %s: unknown colour %r' % (n, c))
            mode = row.get('mode', 'road').lower()
            if mode not in ('road', 'pad'):
                raise ValueError('line %s: invalid mode %r' % (n, mode))
            grouped.setdefault(c, []).append(row)
        result['bounds'] = {k: [min(r[k] for _, r in rows), max(r[k] for _, r in rows)] for k in ('x', 'z', 'elev')}
        for c, points in grouped.items():
            fs = sorted(set(r.get('feature', c) for r in points))
            modes = sorted(set(r.get('mode', 'road').lower() for r in points))
            result['colours'][c] = dict(count=len(points), limit=256, modes=modes, features=fs)
            if len(points) > 256:
                add('error', 'capacity', 'both', '%s: %d sticks exceed 256; game planting skips excess, Python refuses unless forced.' % (c, len(points)))
            base = {re.sub(r'[ _-]*inner$', '', f, flags=re.I) for f in fs}
            if len(base) > 1:
                add('error', 'feature-mapping', 'python', '%s: multiple feature lines map to one colour: %s' % (c, ', '.join(fs)))
            if len(modes) > 1:
                add('error', 'mode', 'both', '%s mixes road and pad.' % c)
            if modes == ['pad'] and len(points) < 3:
                add('warning', 'pad', 'both', '%s pad has fewer than 3 sticks.' % c)
            for a, b in zip(points, points[1:]):
                distance = math.hypot(a['x'] - b['x'], a['z'] - b['z'])
                if distance > 100:
                    add('warning', 'long-span', 'both', '%s: consecutive points span %.1f m (advisory threshold 100 m).' % (c, distance))
        pts = [(r['colour'], r['x'], r['z']) for _, r in rows]
        if save:
            _, _, areas = S.find_sticks(S.read_bytes(save))
            for i, area in enumerate(areas):
                c = S.COLOURS[i]
                retained = keep or c not in grouped
                if retained:
                    if keep and c in grouped and len(grouped[c]) + len(area['sticks']) > 256:
                        add('error', 'existing-capacity', 'python', '%s: new and kept sticks exceed 256.' % c)
                    pts.extend((c + ' (existing)', s['x'], s['z']) for s in area['sticks'])
            result['existing_sticks'] = {S.COLOURS[i]: len(a['sticks']) for i, a in enumerate(areas)}
        else:
            result['needs'].append('needs a save: existing sticks, retained-stick spacing and --keep capacity')
        close, duplicate, first = spacing_pairs(pts, len(rows))
        for i, j, d in first:
            a, b = pts[i], pts[j]
            add('warning', 'spacing', 'both', '%s and %s at (%.3f, %.3f) are %.3f m apart; game planting can skip, Python warns.' % (a[0], b[0], a[1], a[2], d))
        if close > 5:
            add('warning', 'spacing', 'both', '%d pairs are under 0.5 m in total.' % close)
        if duplicate:
            add('warning', 'duplicate', 'both', '%d pairs have identical horizontal coordinates.' % duplicate)
        if extent:
            x0, z0, x1, z1 = extent
            if x0 >= x1 or z0 >= z1 or not all(map(math.isfinite, extent)):
                raise ValueError('extent must be finite and ordered xmin zmin xmax zmax')
            outside = sum(not (x0 <= p[1] <= x1 and z0 <= p[2] <= z1) for p in pts[:len(rows)])
            result['extent'] = list(extent)
            if outside:
                add('warning', 'bounds', 'both', '%d sticks lie outside the supplied site extent; game planting may refuse them.' % outside)
        else:
            result['needs'].append('needs a save/site extent: map bounds (save map extent is not decoded)')
        if path.lower().endswith('.csv'):
            first = S.read_text(path).splitlines()[0].lower()
            if 'easting' in first and 'northing' in first:
                add('warning', 'csv-coordinates', 'in-game', 'Headered easting/northing CSV is interpreted as game coordinates in game; Python applies --origin.')
        if path.lower().endswith(('.xml', '.csv')) and not path.lower().endswith('.sticks.csv'):
            add('info', 'format', 'in-game', 'The import folder lists .dtdesign and .sticks.csv; use the design-file/stakeout workflow for LandXML or PNEZD.')
    except (OSError, ET.ParseError, ValueError, SystemExit, OverflowError) as exc:
        add('error', 'input', 'both', str(exc))
    result['exit_code'] = 2 if any(f['level'] == 'error' for f in findings) else 1 if any(f['level'] == 'warning' for f in findings) else 0
    return result


def render(result):
    lines = ['# Preflight: ' + result['file'], '', 'Bounds (game metres): ' + str(result['bounds']), 'Colours:']
    for colour, data in result['colours'].items():
        lines.append('- %s: %d/%d sticks; modes %s; features %s' % (colour, data['count'], data['limit'], ', '.join(data['modes']), ', '.join(data['features'])))
    lines += ['', 'Findings:']
    lines += ['- %s [%s; %s]: %s' % (f['level'].upper(), f['check'], f['applies'], f['message']) for f in result['findings']]
    lines += ['- ' + n for n in result['needs']]
    lines.append('Exit code: %d' % result['exit_code'])
    return '\n'.join(lines) + '\n'


def main():
    p = argparse.ArgumentParser(description='Read-only design import preflight; distances in metres.')
    p.add_argument('design')
    p.add_argument('--origin', nargs=2, type=float, default=(0, 0), metavar=('E0', 'N0'))
    p.add_argument('--save', help='read existing sticks from a save; never writes it')
    p.add_argument('--keep', action='store_true', help='check Python import with --keep')
    p.add_argument('--extent', nargs=4, type=float, metavar=('XMIN', 'ZMIN', 'XMAX', 'ZMAX'))
    p.add_argument('--report', help='write report to .json or .md')
    a = p.parse_args()
    if a.report:
        if not a.report.lower().endswith(('.json', '.md')):
            p.error('--report must end in .json or .md')
        for protected in (a.design, a.save):
            if protected and (os.path.realpath(a.report) == os.path.realpath(protected) or (os.path.exists(a.report) and os.path.samefile(a.report, protected))):
                p.error('report must not overwrite an input')
    result = preflight(a.design, a.origin, a.save, a.extent, a.keep)
    report = render(result)
    print(report, end='')
    if a.report:
        try:
            with open(a.report, 'w', encoding='utf-8', newline='\n') as f:
                f.write(json.dumps(result, indent=2, allow_nan=False) + '\n' if a.report.lower().endswith('.json') else report)
        except OSError as e:
            print('report: ' + str(e), file=sys.stderr)
            return 2
    return result['exit_code']


if __name__ == '__main__':
    sys.exit(main())
