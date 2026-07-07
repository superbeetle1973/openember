#!/usr/bin/env python3
"""Validate OpenEmber recipe JSON files against recipes/schema.json.

Usage:
    python3 tools/validate_recipe.py recipes/*.json

Falls back to a built-in structural check if `jsonschema` isn't installed, so it
runs with a stock Python. Exit code is non-zero if any file fails.
"""
import json
import sys
import pathlib

HERE = pathlib.Path(__file__).resolve().parent
SCHEMA_PATH = HERE.parent / "recipes" / "schema.json"
ADV_TYPES = {"time", "probe", "grill", "manual"}


def basic_check(doc: dict) -> list[str]:
    errs = []
    if not isinstance(doc.get("id"), str) or not doc["id"]:
        errs.append("missing/invalid 'id'")
    steps = doc.get("steps")
    if not isinstance(steps, list) or not steps:
        errs.append("'steps' must be a non-empty array")
        return errs
    if len(steps) > 16:
        errs.append(f"too many steps ({len(steps)} > 16)")
    for i, st in enumerate(steps):
        sp = st.get("setpointF")
        if not isinstance(sp, (int, float)) or not (150 <= sp <= 500):
            errs.append(f"step {i}: setpointF must be 150–500")
        adv = st.get("advance", {})
        t = adv.get("type")
        if t not in ADV_TYPES:
            errs.append(f"step {i}: advance.type must be one of {sorted(ADV_TYPES)}")
        if t == "time" and not isinstance(adv.get("seconds"), int):
            errs.append(f"step {i}: time step needs integer 'seconds'")
        if t in ("probe", "grill") and not isinstance(adv.get("targetF"), (int, float)):
            errs.append(f"step {i}: {t} step needs numeric 'targetF'")
        if t == "probe" and adv.get("probe", 0) not in (0, 1):
            errs.append(f"step {i}: probe index must be 0 or 1")
    return errs


def validate(path: pathlib.Path) -> list[str]:
    try:
        doc = json.loads(path.read_text())
    except json.JSONDecodeError as e:
        return [f"invalid JSON: {e}"]
    try:
        import jsonschema  # type: ignore
        schema = json.loads(SCHEMA_PATH.read_text())
        v = jsonschema.Draft7Validator(schema)
        return [f"{e.json_path}: {e.message}" for e in v.iter_errors(doc)]
    except ImportError:
        return basic_check(doc)


def main(argv: list[str]) -> int:
    files = [pathlib.Path(a) for a in argv] or sorted((HERE.parent / "recipes").glob("*.json"))
    files = [f for f in files if f.name != "schema.json"]
    failed = 0
    for f in files:
        errs = validate(f)
        if errs:
            failed += 1
            print(f"✗ {f}")
            for e in errs:
                print(f"    {e}")
        else:
            print(f"✓ {f}")
    print(f"\n{len(files) - failed}/{len(files)} valid")
    return 1 if failed else 0


if __name__ == "__main__":
    raise SystemExit(main(sys.argv[1:]))
