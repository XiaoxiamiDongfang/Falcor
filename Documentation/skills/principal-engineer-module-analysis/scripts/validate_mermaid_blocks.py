#!/usr/bin/env python3
"""Validate Mermaid blocks in a markdown file.

Checks:
1) Static lint (always): block header, sequence safety rules.
2) Parser/render check (optional): uses mmdc if available.
"""

from __future__ import annotations

import argparse
import json
import re
import shutil
import subprocess
import sys
import tempfile
from dataclasses import dataclass
from pathlib import Path
from typing import List, Optional


DIAGRAM_HEADERS = ("flowchart", "classDiagram", "sequenceDiagram")
BANNED_PARTICIPANT_CHARS = set("*/():")
SEQUENCE_ARROW_HINTS = ("->", "<-")


@dataclass
class MermaidBlock:
    index: int
    start_line: int
    lines: List[str]


def parse_args() -> argparse.Namespace:
    parser = argparse.ArgumentParser(description="Validate Mermaid blocks in markdown.")
    parser.add_argument("markdown_path", help="Markdown file path.")
    parser.add_argument("--strict", action="store_true", help="Fail if no Mermaid blocks exist.")
    parser.add_argument(
        "--min-flowcharts",
        type=int,
        default=0,
        help="Minimum number of flowchart blocks required (default: 0).",
    )
    parser.add_argument(
        "--require-classdiagram",
        action="store_true",
        help="Require at least one classDiagram block.",
    )
    parser.add_argument(
        "--require-sequence",
        action="store_true",
        help="Require at least one sequenceDiagram block.",
    )
    return parser.parse_args()


def extract_mermaid_blocks(text: str) -> List[MermaidBlock]:
    blocks: List[MermaidBlock] = []
    lines = text.splitlines()
    in_block = False
    buffer: List[str] = []
    start_line = -1
    block_index = 0

    for i, line in enumerate(lines, start=1):
        stripped = line.strip()
        if not in_block and stripped == "```mermaid":
            in_block = True
            buffer = []
            start_line = i + 1
            continue
        if in_block and stripped == "```":
            block_index += 1
            blocks.append(MermaidBlock(index=block_index, start_line=start_line, lines=buffer[:]))
            in_block = False
            buffer = []
            start_line = -1
            continue
        if in_block:
            buffer.append(line)

    return blocks


def detect_diagram_type(block: MermaidBlock) -> Optional[str]:
    for line in block.lines:
        stripped = line.strip()
        if not stripped or stripped.startswith("%%"):
            continue
        for header in DIAGRAM_HEADERS:
            if stripped.startswith(header):
                return header
        return None
    return None


def validate_sequence_block(block: MermaidBlock) -> List[dict]:
    errors: List[dict] = []
    participant_pattern = re.compile(r"^participant\s+([A-Za-z0-9_]+)(?:\s+as\s+(.+))?$")

    for offset, line in enumerate(block.lines):
        line_number = block.start_line + offset
        stripped = line.strip()

        if not stripped or stripped.startswith("%%"):
            continue

        if stripped.startswith("participant "):
            if not participant_pattern.match(stripped):
                errors.append(
                    {
                        "block_index": block.index,
                        "line": line_number,
                        "message": "Invalid participant declaration. Use alias [A-Za-z0-9_]+ with optional label.",
                    }
                )
            if any(char in stripped for char in BANNED_PARTICIPANT_CHARS):
                errors.append(
                    {
                        "block_index": block.index,
                        "line": line_number,
                        "message": "Participant declaration contains banned characters: *, /, (, ), :",
                    }
                )

        if any(token in stripped for token in SEQUENCE_ARROW_HINTS) and ";" in stripped:
            errors.append(
                {
                    "block_index": block.index,
                    "line": line_number,
                    "message": "Sequence message line contains ';'. Use one statement per line without semicolon.",
                }
            )

    return errors


def validate_static(blocks: List[MermaidBlock]) -> List[dict]:
    errors: List[dict] = []
    for block in blocks:
        diagram_type = detect_diagram_type(block)
        if diagram_type is None:
            errors.append(
                {
                    "block_index": block.index,
                    "line": block.start_line,
                    "message": "Missing Mermaid diagram header (flowchart/classDiagram/sequenceDiagram).",
                }
            )
            continue

        if diagram_type == "sequenceDiagram":
            errors.extend(validate_sequence_block(block))
    return errors


def count_diagram_types(blocks: List[MermaidBlock]) -> dict:
    counts = {header: 0 for header in DIAGRAM_HEADERS}
    for block in blocks:
        diagram_type = detect_diagram_type(block)
        if diagram_type in counts:
            counts[diagram_type] += 1
    return counts


def validate_structure_policy(
    diagram_counts: dict,
    *,
    min_flowcharts: int,
    require_classdiagram: bool,
    require_sequence: bool,
) -> List[dict]:
    errors: List[dict] = []
    if min_flowcharts > 0 and diagram_counts.get("flowchart", 0) < min_flowcharts:
        errors.append(
            {
                "block_index": 0,
                "line": 0,
                "message": f"Policy check failed: flowchart count {diagram_counts.get('flowchart', 0)} < required {min_flowcharts}.",
            }
        )
    if require_classdiagram and diagram_counts.get("classDiagram", 0) < 1:
        errors.append(
            {
                "block_index": 0,
                "line": 0,
                "message": "Policy check failed: missing required classDiagram block.",
            }
        )
    if require_sequence and diagram_counts.get("sequenceDiagram", 0) < 1:
        errors.append(
            {
                "block_index": 0,
                "line": 0,
                "message": "Policy check failed: missing required sequenceDiagram block.",
            }
        )
    return errors


def validate_with_mmdc(blocks: List[MermaidBlock], mmdc_path: str) -> List[dict]:
    errors: List[dict] = []
    with tempfile.TemporaryDirectory(prefix="mermaid-validate-") as tmp_dir:
        tmp_root = Path(tmp_dir)
        for block in blocks:
            input_path = tmp_root / f"block_{block.index}.mmd"
            output_path = tmp_root / f"block_{block.index}.svg"
            input_path.write_text("\n".join(block.lines) + "\n", encoding="utf-8")

            proc = subprocess.run(
                [mmdc_path, "-i", str(input_path), "-o", str(output_path)],
                capture_output=True,
                text=True,
                check=False,
            )
            if proc.returncode != 0:
                stderr = (proc.stderr or "").strip()
                stdout = (proc.stdout or "").strip()
                detail = stderr or stdout or "mmdc failed without output."
                errors.append(
                    {
                        "block_index": block.index,
                        "line": block.start_line,
                        "message": f"mmdc parse/render failed: {detail}",
                    }
                )
    return errors


def main() -> int:
    args = parse_args()
    markdown_path = Path(args.markdown_path)

    if not markdown_path.exists():
        print(json.dumps({"ok": False, "error": f"File not found: {markdown_path}"}))
        return 1

    text = markdown_path.read_text(encoding="utf-8")
    blocks = extract_mermaid_blocks(text)
    diagram_counts = count_diagram_types(blocks)

    if args.strict and not blocks:
        print(
            json.dumps(
                {
                    "ok": False,
                    "path": str(markdown_path),
                    "block_count": 0,
                    "static_errors": [
                        {
                            "block_index": 0,
                            "line": 0,
                            "message": "No Mermaid blocks found in strict mode.",
                        }
                    ],
                    "parser_errors": [],
                },
                indent=2,
            )
        )
        return 1

    static_errors = validate_static(blocks)
    policy_errors = validate_structure_policy(
        diagram_counts,
        min_flowcharts=max(args.min_flowcharts, 0),
        require_classdiagram=args.require_classdiagram,
        require_sequence=args.require_sequence,
    )
    all_static_errors = static_errors + policy_errors
    parser_errors: List[dict] = []
    mmdc_path = shutil.which("mmdc")
    parser_checked = False

    if mmdc_path and not all_static_errors:
        parser_checked = True
        parser_errors = validate_with_mmdc(blocks, mmdc_path)

    if not mmdc_path:
        print("warning: mmdc not found, parser/render validation skipped", file=sys.stderr)

    ok = not all_static_errors and not parser_errors
    result = {
        "ok": ok,
        "path": str(markdown_path),
        "block_count": len(blocks),
        "diagram_counts": diagram_counts,
        "mmdc_found": bool(mmdc_path),
        "parser_checked": parser_checked,
        "static_errors": all_static_errors,
        "parser_errors": parser_errors,
    }
    print(json.dumps(result, indent=2))
    return 0 if ok else 1


if __name__ == "__main__":
    raise SystemExit(main())
