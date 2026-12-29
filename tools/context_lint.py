"""Offline Markdown and governance checks. Run from any directory with Python 3."""

import argparse
import json
import re
import sys
from pathlib import Path
from urllib.parse import unquote

ROOT = Path(__file__).resolve().parents[1]
REGISTER = Path("context/DECISION_REGISTER.md")
SCORECARD = Path("roadmap/KPI_SCORECARD.md")
CHANGELOG = Path("context/CHANGELOG.md")
PROJECT = Path("unreal/SurvivalGame.uproject")

# These four existing rows pair confirmed direction with a provisional scope.
# Protect both statuses. Every other row must carry a single status.
MIXED = {"D-010", "D-015", "D-018", "D-023"}
PROTECTED = {"D-013": "P", "D-017": "R", "D-019": "R", "D-020": "R",
             **dict.fromkeys(MIXED, "C/P")}
DECISION = re.compile(r"\bD-[0-9]{3}\b")
LINK_START = re.compile(r"\]\(\s*|^ {0,3}\[[^\]]+\]:\s*")


def destinations(text):
    """Yield (line, target) for inline links, images and reference definitions."""
    fence = ""
    pending = False
    for number, line in enumerate(text.splitlines(), 1):
        if fence:
            if line.strip().startswith(fence) and not line.strip().strip(fence[0]):
                fence = ""
            continue
        marker = re.match(r"^ {0,3}(`{3,}|~{3,})", line)
        if marker:
            fence = marker[1]
            continue
        line = re.sub(r"(`+).*?\1", "", line)
        if pending:
            line = "](" + line
            pending = False
        for start in LINK_START.finditer(line):
            rest = line[start.end():]
            if not rest:
                pending = True
                continue
            if rest.startswith("<"):
                yield number, rest[1:].partition(">")[0]
                continue
            # A destination can contain balanced parentheses and escapes.
            depth = 0
            escaped = False
            target = []
            for ch in rest:
                if escaped:
                    escaped = False
                elif ch == "\\":
                    escaped = True
                    continue
                elif ch.isspace() or (ch == ")" and not depth):
                    break
                elif ch == "(":
                    depth += 1
                elif ch == ")":
                    depth -= 1
                target.append(ch)
            yield number, "".join(target)


def cells(line):
    return [cell.strip() for cell in line.strip().strip("|").split("|")]


def check_register(text, errors):
    seen = set()
    for number, line in enumerate(text.splitlines(), 1):
        if not line.lstrip().startswith("|"):
            continue
        row = cells(line)
        key = row[0]
        if key == "ID" or re.fullmatch(r":?-+:?", key):
            continue
        where = f"{REGISTER}:{number}"
        if len(row) != 4 or not DECISION.fullmatch(key):
            errors.append(f"{where}: malformed decision row {key!r}")
            continue
        expected = f"D-{len(seen) + 1:03d}"
        if key in seen:
            errors.append(f"{where}: duplicate {key}")
        elif key != expected:
            errors.append(f"{where}: expected {expected}, found {key}")
        seen.add(key)
        status = row[1]
        statuses = status.split("/") if key in MIXED else [status]
        if any(s not in {"C", "R", "P"} for s in statuses):
            errors.append(f"{where}: invalid status {status!r} for {key}")
        if key in PROTECTED and status != PROTECTED[key]:
            errors.append(f"{where}: {key} must remain {PROTECTED[key]}")
    baseline = {f"D-{i:03d}" for i in range(1, 25)}
    for missing in sorted(baseline - seen):
        errors.append(f"{REGISTER}: missing decision {missing}")
    return seen


def check_evidence(scorecard, changelog, errors):
    rows = []
    for line in scorecard.splitlines():
        if line.lstrip().startswith("|"):
            rows.append(cells(line))
        elif rows:
            break
    expected = [f"K{i:02d}" for i in range(1, 21)]
    if (not re.search(r"^# \S", scorecard, re.M) or len(rows) != 22
            or rows[0][0] != "KPI" or len(rows[0]) != 5
            or not all(re.fullmatch(r":?-{3,}:?", cell) for cell in rows[1])
            or len(rows[1]) != 5 or [r[0] for r in rows[2:]] != expected
            or any(len(row) != 5 or not all(row) for row in rows[2:])):
        errors.append(f"{SCORECARD}: expected title and complete five-column K01-K20 table")
    entries = re.split(r"^## ", changelog, flags=re.M)
    if (not re.search(r"^# \S", entries[0], re.M) or len(entries) < 2
            or any(not re.match(r"\d{4}-\d{2}-\d{2}\b", entry)
                   or not entry.partition("\n")[2].strip() for entry in entries[1:])):
        errors.append(f"{CHANGELOG}: expected title and non-empty dated entries")


def lint(root=ROOT):
    errors = []

    def read(path):
        try:
            return (root / path).read_text(encoding="utf-8")
        except (OSError, UnicodeError) as exc:
            errors.append(f"{path}: {exc}")
            return ""

    paths = {REGISTER, SCORECARD, CHANGELOG, Path("README.md"), Path("AGENTS.md")}
    for folder in ("context", "roadmap"):
        paths.update(p.relative_to(root) for p in (root / folder).rglob("*.md"))
    docs = {path: read(path) for path in sorted(paths)}
    decisions = check_register(docs[REGISTER], errors)
    check_evidence(docs[SCORECARD], docs[CHANGELOG], errors)
    try:
        project = json.loads(read(PROJECT))
        if not isinstance(project, dict) or project.get("EngineAssociation") != "5.5":
            errors.append(f'{PROJECT}: EngineAssociation must be "5.5"')
    except ValueError as exc:
        errors.append(f"{PROJECT}: invalid JSON ({exc})")

    for path, text in docs.items():
        for line, url in destinations(text):
            if re.match(r"(?:[a-z][a-z0-9+.-]*:|/|#)", url, re.I):
                continue
            local = unquote(re.split(r"[?#]", url, maxsplit=1)[0])
            if local and not (root / path.parent / local).exists():
                errors.append(f"{path}:{line}: broken link {url}")
        if path.parts[0] in {"context", "roadmap"}:
            for number, line in enumerate(text.splitlines(), 1):
                for ref in DECISION.findall(line):
                    if ref not in decisions:
                        errors.append(f"{path}:{number}: unknown decision {ref}")
    return errors


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--root", type=Path, default=ROOT)
    errors = lint(parser.parse_args().root)
    if errors:
        print(*errors, sep="\n", file=sys.stderr)
        return 1
    print("Context lint passed (links, decisions, UE 5.5, K01-K20 and change log).")
    return 0


if __name__ == "__main__":
    sys.exit(main())
