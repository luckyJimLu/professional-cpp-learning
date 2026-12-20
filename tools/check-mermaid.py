#!/usr/bin/env python3
"""Static pre-check for Mermaid code blocks in Markdown files.

Catches common syntax errors before commit or build without requiring a
browser or external PlantUML server. Full parser verification still lives
in tests/mermaid.spec.ts (npm run test:e2e).

Usage:
    python3 tools/check-mermaid.py                 # scan entire repository
    python3 tools/check-mermaid.py file1.md ...    # scan specific files
"""

from __future__ import annotations

import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
SKIP_PREFIXES = ("node_modules/", "public/", "slides/node_modules/", ".git/", ".agents/", ".opencode/", ".aistudio/", ".cpv/", ".impeccable/", ".vscode/", ".github/")

VALID_STARTS = (
    "flowchart",
    "graph",
    "sequenceDiagram",
    "classDiagram",
    "stateDiagram",
    "stateDiagram-v2",
    "erDiagram",
    "xychart-beta",
    "architecture-beta",
    "gantt",
    "pie",
    "gitGraph",
    "mindmap",
    "timeline",
    "C4Context",
    "C4Container",
    "C4Component",
    "C4Dynamic",
    "C4Deployment",
)

FENCE_RE = re.compile(r"^(\s*)(`{3,}|~{3,})(.*)$")
UNQUOTED_PAREN_LABEL_RE = re.compile(r"\[([^\]\"'\n]+)\]")
SUBGRAPH_RE = re.compile(r"^\s*subgraph\b")
SEQ_OPEN_RE = re.compile(r"^\s*(?:loop|alt|opt|par|rect|critical|break)\b")
BLOCK_END_RE = re.compile(r"^\s*end\s*$")


def check_block(rel_path: str, start_line: int, buf: list[str]) -> list[str]:
    issues: list[str] = []
    body = "\n".join(buf).strip()
    if not body:
        return [f"{rel_path}:{start_line}: empty mermaid block"]

    non_empty = [ln.strip() for ln in buf if ln.strip()]
    idx = 0
    while idx < len(non_empty) and (
        non_empty[idx].startswith("%%{")
        or non_empty[idx].startswith("%%")
        or non_empty[idx] == "---"
    ):
        if non_empty[idx] == "---":
            idx += 1
            while idx < len(non_empty) and non_empty[idx] != "---":
                idx += 1
        elif non_empty[idx].startswith("%%{") and "}%%" not in non_empty[idx]:
            while idx < len(non_empty) and "}%%" not in non_empty[idx]:
                idx += 1
        idx += 1

    decl = non_empty[idx] if idx < len(non_empty) else ""
    if not decl:
        return [f"{rel_path}:{start_line}: no diagram declaration found"]
    if not any(decl.startswith(prefix) for prefix in VALID_STARTS):
        issues.append(
            f"{rel_path}:{start_line}: unknown diagram declaration '{decl[:50]}'"
        )
        return issues

    if decl.startswith(("flowchart", "graph")):
        for offset, line in enumerate(buf, 1):
            stripped = line.strip()
            if not stripped or stripped.startswith("%%"):
                continue
            if stripped.count('"') % 2 != 0:
                issues.append(
                    f"{rel_path}:{start_line + offset}: unbalanced double quotes: {stripped[:60]}"
                )
            for match in UNQUOTED_PAREN_LABEL_RE.finditer(stripped):
                label = match.group(1)
                # Ignore valid cylinder shape syntax: id[(Label)]
                if label.startswith("(") and label.endswith(")"):
                    inner = label[1:-1]
                    if "(" not in inner and ")" not in inner:
                        continue
                if "(" in label or ")" in label:
                    issues.append(
                        f"{rel_path}:{start_line + offset}: unquoted parentheses in node label '[{label}]'"
                    )
        subgraph_count = sum(1 for ln in buf if SUBGRAPH_RE.match(ln))
        end_count = sum(1 for ln in buf if BLOCK_END_RE.match(ln))
        if subgraph_count > end_count:
            issues.append(
                f"{rel_path}:{start_line}: unclosed subgraph ({subgraph_count} subgraph vs {end_count} end)"
            )

    if decl.startswith("sequenceDiagram"):
        open_count = sum(1 for ln in buf if SEQ_OPEN_RE.match(ln))
        end_count = sum(1 for ln in buf if BLOCK_END_RE.match(ln))
        if open_count != end_count:
            issues.append(
                f"{rel_path}:{start_line}: sequence block mismatch ({open_count} open vs {end_count} end)"
            )

    return issues


def scan_file(path: Path) -> tuple[int, list[str]]:
    rel_path = path.relative_to(ROOT).as_posix() if path.is_relative_to(ROOT) else str(path)
    text = path.read_text(encoding="utf-8", errors="ignore")
    lines = text.splitlines()

    in_mermaid = False
    fence_char = ""
    fence_len = 0
    start_line = 0
    buf: list[str] = []
    block_count = 0
    issues: list[str] = []

    for line_no, line in enumerate(lines, 1):
        match = FENCE_RE.match(line)
        if not in_mermaid:
            if match and match.group(3).strip().split()[:1] == ["mermaid"]:
                in_mermaid = True
                fence_char = match.group(2)[0]
                fence_len = len(match.group(2))
                start_line = line_no
                buf = []
        else:
            if (
                match
                and match.group(2)[0] == fence_char
                and len(match.group(2)) >= fence_len
                and not match.group(3).strip()
            ):
                block_count += 1
                issues.extend(check_block(rel_path, start_line, buf))
                in_mermaid = False
            else:
                buf.append(line)

    if in_mermaid:
        issues.append(f"{rel_path}:{start_line}: unclosed mermaid code fence")

    return block_count, issues


def collect_targets(args: list[str]) -> list[Path]:
    if args:
        return [
            (Path(a) if Path(a).is_absolute() else ROOT / a)
            for a in args
            if a.endswith(".md") and (Path(a) if Path(a).is_absolute() else ROOT / a).is_file()
        ]
    results: list[Path] = []
    for path in sorted(ROOT.rglob("*.md")):
        rel = path.relative_to(ROOT).as_posix()
        if rel.startswith(SKIP_PREFIXES):
            continue
        results.append(path)
    return results


def main() -> int:
    targets = collect_targets(sys.argv[1:])
    total_blocks = 0
    all_issues: list[str] = []

    for path in targets:
        count, issues = scan_file(path)
        total_blocks += count
        all_issues.extend(issues)

    if all_issues:
        for issue in all_issues:
            print(f"FAIL {issue}", file=sys.stderr)
        print(
            f"Checked {len(targets)} markdown file(s), {total_blocks} mermaid block(s): {len(all_issues)} issue(s).",
            file=sys.stderr,
        )
        return 1

    print(
        f"PASS: checked {len(targets)} markdown file(s), {total_blocks} mermaid block(s), 0 issues."
    )
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
