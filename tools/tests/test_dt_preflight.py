import json
import importlib.util
import math
import random
import time
import os
from pathlib import Path
import subprocess
import sys
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[2]
SCRIPT = ROOT / 'tools' / 'dt_preflight.py'
SAMPLES = ROOT / 'tools' / 'samples'
spec = importlib.util.spec_from_file_location('dt_preflight', SCRIPT)
preflight_module = importlib.util.module_from_spec(spec)
spec.loader.exec_module(preflight_module)


def run(path, *args, cwd=None):
    return subprocess.run([sys.executable, '-I', str(SCRIPT), str(path), *map(str, args)], cwd=cwd, capture_output=True, text=True)


class Preflight(unittest.TestCase):
    def test_spacing_matches_brute_force(self):
        rng = random.Random(731)
        for size in (0, 1, 30, 150):
            points = [('new', rng.uniform(-4, 4), rng.uniform(-4, 4))
                      for _ in range(size)]
            points += [('edge', -1.0, -1.0), ('edge', -0.5, -1.0),
                       ('duplicate', -1.0, -1.0)]
            for new_count in (0, len(points) // 2, len(points)):
                close = duplicate = 0
                first = []
                for i, a in enumerate(points[:new_count]):
                    for j in range(i + 1, len(points)):
                        b = points[j]
                        d = math.hypot(a[1] - b[1], a[2] - b[2])
                        if d < .5:
                            close += 1
                            if len(first) < 5:
                                first.append((i, j, d))
                        if d == 0:
                            duplicate += 1
                self.assertEqual(preflight_module.spacing_pairs(points, new_count),
                                 (close, duplicate, first))

    @unittest.skipIf(os.environ.get('DT_SKIP_PERF'), 'DT_SKIP_PERF is set')
    def test_spacing_performance(self):
        rng = random.Random(1337)
        points = [('point', rng.uniform(-1000, 1000), rng.uniform(-1000, 1000))
                  for _ in range(50000)]
        start = time.perf_counter()
        close, _, _ = preflight_module.spacing_pairs(points, len(points))
        elapsed = time.perf_counter() - start
        print('50k spacing timing: %.3f s' % elapsed)
        self.assertGreater(close, 0)
        self.assertLess(elapsed, 2.0)

    def test_samples(self):
        for name, code, finding in [('good.csv', 0, 'black: 2/256'), ('too_many.csv', 2, 'capacity'), ('too_close.csv', 1, 'spacing'), ('curve.xml', 1, 'unsupported-geometry')]:
            with self.subTest(name=name):
                p = run(SAMPLES / name)
                self.assertEqual(p.returncode, code, p.stdout + p.stderr)
                self.assertIn(finding, p.stdout)
                self.assertIn('needs a save', p.stdout)

    def test_read_only_and_reports(self):
        with tempfile.TemporaryDirectory() as tmp:
            source = Path(tmp) / 'input.csv'
            source.write_bytes((SAMPLES / 'good.csv').read_bytes())
            before = source.read_bytes(), source.stat().st_mtime_ns
            p = run(source, cwd=tmp)
            self.assertEqual(p.returncode, 0, p.stderr)
            self.assertEqual((source.read_bytes(), source.stat().st_mtime_ns), before)
            self.assertEqual([p.name for p in Path(tmp).iterdir()], ['input.csv'])
            report = Path(tmp) / 'result.json'
            self.assertEqual(run(source, '--report', report).returncode, 0)
            self.assertEqual(json.loads(report.read_text())['colours']['green']['count'], 3)
            self.assertEqual(run(source, '--report', source).returncode, 2)
            self.assertEqual(source.read_bytes(), before[0])

    def test_extent_and_share(self):
        with tempfile.TemporaryDirectory() as tmp:
            design = Path(tmp) / 'test.dtdesign'
            design.write_text('# Survey and Design design v1\nsite Test\nred,road,0,0,1\nred,road,10,0,2\n')
            p = run(design, '--extent', -1, -1, 5, 5)
            self.assertEqual(p.returncode, 1, p.stdout + p.stderr)
            self.assertIn('outside', p.stdout)
            self.assertIn('does not import it directly', p.stdout)

    def test_missing_elevation_and_bad_numbers(self):
        with tempfile.TemporaryDirectory() as tmp:
            design = Path(tmp) / 'bad.xml'
            design.write_text('<LandXML><PlanFeature name="red road"><Line><Start>0 0</Start><End>1 1 2</End></Line></PlanFeature></LandXML>')
            p = run(design)
            self.assertEqual(p.returncode, 2)
            self.assertIn('no elevation', p.stdout)


if __name__ == '__main__':
    unittest.main()
