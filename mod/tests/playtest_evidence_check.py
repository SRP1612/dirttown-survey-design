"""Verify ramp evidence even when a checklist item was already checked."""
import importlib.util
from pathlib import Path
import sys
spec = importlib.util.spec_from_file_location("evidence", Path(__file__).resolve().parents[2] / "dev" / "evidence.py")
module = importlib.util.module_from_spec(spec)
sys.modules[spec.name] = module
spec.loader.exec_module(module)
warnings = []
groups = module.load_records(Path(sys.argv[1]), warnings)
assert len(groups) == 1
findings = module.assess(next(iter(groups.values())))
for key in ("RR4", "RR5"):
    assert findings[key].status == "pass", (key, findings.get(key))
    print(key, "pass")
