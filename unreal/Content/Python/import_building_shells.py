"""Editor entry point for Package 22 roofed building shells.

    import import_building_shells as s
    plan = s.plan_shells(aoi="core")
    s.apply_shells(plan)

Needs the GeometryScripting plugin enabled. Not yet run in UE 5.5.
"""
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[3]
if str(ROOT / "tools") not in sys.path:
    sys.path.insert(0, str(ROOT / "tools"))

from ue_importer.building_shells import plan_shells as _plan, apply_shells as _apply  # noqa: E402


def plan_shells(aoi="surround", bundle=None):
    return _plan(bundle or ROOT / "data" / "gemenos_pilot", aoi)


def apply_shells(plan, replace_existing=False, unreal_mod=None):
    if unreal_mod is None:
        import unreal as unreal_mod
    return _apply(plan, unreal_mod, replace_existing)
