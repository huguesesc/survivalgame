"""Synthetic repository mutations never write to the production documents."""

import subprocess
import sys

import pytest

import context_lint as lint


@pytest.fixture
def repo(tmp_path):
    def write(path, text):
        file = tmp_path / path
        file.parent.mkdir(parents=True, exist_ok=True)
        file.write_text(text, encoding="utf-8")

    write("AGENTS.md", "# Instructions\n")
    write("README.md", "[notes](context/topic/notes.md)\n")
    write("context/topic/notes.md", "[root](../../README.md#section) D-024\n")
    write(lint.PROJECT, '{"EngineAssociation": "5.5"}')
    write(lint.CHANGELOG, "# Log\n\n## 2026-12-25 · Entry\n- Tested D-001\n")
    write(lint.SCORECARD, "# KPIs\n| KPI | Metric | Target | Gate | Observed |\n"
          "|---|---|---|---|---|\n" +
          "".join(f"| K{i:02d} | item | pass | M0 | pending |\n" for i in range(1, 21)))
    statuses = ["C"] * 24
    for i in (10, 15, 18, 23):
        statuses[i - 1] = "C/P"
    statuses[12] = "P"
    for i in (17, 19, 20):
        statuses[i - 1] = "R"
    write(lint.REGISTER, "# Register\n| ID | Status | Decision | Gate |\n|---|---|---|---|\n" +
          "".join(f"| D-{i:03d} | {s} | item | M0 |\n" for i, s in enumerate(statuses, 1)))
    assert lint.lint(tmp_path) == []
    return tmp_path


def test_live_repository():
    assert lint.lint() == []


@pytest.mark.parametrize("path, link", [
    ("README.md", "[bad](missing.md#top)"),
    ("AGENTS.md", "![bad](missing.png)"),
    ("context/topic/notes.md", "[bad](../missing.md \"title\")"),
    ("roadmap/next.md", "[source]: <missing file.md>"),
    ("roadmap/next.md", "[source](\n missing.md)"),
])
def test_broken_links(repo, path, link):
    (repo / path).write_text(link, encoding="utf-8")
    errors = lint.lint(repo)
    assert len(errors) == 1
    line = len(link.splitlines())
    assert errors[0].replace("\\", "/").startswith(f"{path}:{line}: broken link")
    assert "missing" in errors[0]


def test_valid_targets(repo):
    (repo / "a (b).md").touch()
    (repo / "README.md").write_text(
        "[a](#top) [b](https://example.org) [c](http://example.org) "
        "[d](mailto:owner@example.org) [e](sandbox:/file)\n"
        "[f](a%20(b).md?raw=1#part) [g](<a (b).md> \"title\")\n"
        "`[code](ignored)`\n~~~md\n[example](ignored)\n~~~\n", encoding="utf-8")
    assert lint.lint(repo) == []


@pytest.mark.parametrize("value", ['"5.6"', '5.5', 'null'])
def test_engine_pin(repo, value):
    (repo / lint.PROJECT).write_text('{"EngineAssociation": ' + value + '}', encoding="utf-8")
    assert any("EngineAssociation" in e for e in lint.lint(repo))


@pytest.mark.parametrize("old, new, message", [
    ("D-002", "D-001", "duplicate D-001"),
    ("D-002", "D-025", "expected D-002"),
    ("D-002", "D-02", "malformed decision"),
    ("D-002 | C", "D-002 | O", "invalid status"),
    ("D-002 | C", "D-002 | C/P", "invalid status"),
    ("D-010 | C/P", "D-010 | C", "D-010 must remain C/P"),
    ("D-013 | P", "D-013 | C", "D-013 must remain P"),
    ("D-017 | R", "D-017 | C", "D-017 must remain R"),
    ("D-019 | R", "D-019 | C", "D-019 must remain R"),
    ("D-020 | R", "D-020 | C", "D-020 must remain R"),
])
def test_register(repo, old, new, message):
    file = repo / lint.REGISTER
    file.write_text(file.read_text(encoding="utf-8").replace(old, new), encoding="utf-8")
    assert any(message in e for e in lint.lint(repo))


def test_missing_final_row(repo):
    file = repo / lint.REGISTER
    file.write_text(file.read_text(encoding="utf-8").split("| D-024")[0], encoding="utf-8")
    assert any("missing decision D-024" in e for e in lint.lint(repo))


def test_append_decision(repo):
    with (repo / lint.REGISTER).open("a", encoding="utf-8") as register:
        register.write("| D-025 | R | experiment | M0 |\n")
    assert lint.lint(repo) == []


@pytest.mark.parametrize("path", ["context/topic/notes.md", "roadmap/next.md"])
def test_unknown_reference_cli(repo, path):
    (repo / path).write_text("D-001/D-999\n", encoding="utf-8")
    result = subprocess.run([sys.executable, lint.__file__, "--root", str(repo)],
                            capture_output=True, text=True)
    assert result.returncode == 1
    assert f"{path}:1: unknown decision D-999" in result.stderr.replace("\\", "/")


@pytest.mark.parametrize("path, contents", [
    (lint.SCORECARD, ""), (lint.SCORECARD, "# KPIs\n| K01 | only |\n"),
    (lint.CHANGELOG, ""), (lint.CHANGELOG, "# Log\n## 2026-12-25\n"),
    (lint.PROJECT, "{invalid"),
])
def test_malformed_documents(repo, path, contents):
    (repo / path).write_text(contents, encoding="utf-8")
    assert any(str(path) in e for e in lint.lint(repo))
