#!/usr/bin/env python3
"""Generates docs/php-api.md out of php/stubs/cursestone.php.

The stub is the single source of the documented API: every class and
method with its docblock lands in the markdown, grouped by section
comment ("== Section ==" lines inside the stub are not used; classes
appear in file order). The output is fully rewritten on every run.

Usage:
    scripts/gen_api_docs.py            # regenerate docs/php-api.md
    scripts/gen_api_docs.py --check    # exit 1 when the file is stale
"""
import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
STUB = ROOT / "php" / "stubs" / "cursestone.php"
OUT = ROOT / "docs" / "php-api.md"

METHOD_RE = re.compile(
    r"(?P<doc>(?:[ \t]*/\*\*.*?\*/[ \t]*\n)?)"
    r"[ \t]*public\s+(?P<static>static\s+)?function\s+(?P<name>\w+)"
    r"\((?P<params>[^)]*)\)(?P<ret>[^;{]*)\{",
    re.S,
)
CLASS_RE = re.compile(
    r"(?P<doc>(?:[ \t]*/\*\*.*?\*/[ \t]*\n)*)"
    r"[ \t]*(?:abstract\s+|final\s+)?class\s+(?P<name>\w+)(?P<extends>[^{]*)\{",
    re.S,
)
PROP_RE = re.compile(r"[ \t]*public\s+\$(\w+);")


def clean_doc(text: str) -> list[str]:
    lines = []
    for line in text.splitlines():
        line = line.strip()
        if line.startswith("/**"):
            line = line[3:]
        if line.endswith("*/"):
            line = line[:-2]
        line = line.strip().lstrip("*").strip()
        # @brief carries the description itself; other tags are dropped
        # because the signature below carries the same information.
        if line.startswith("@brief"):
            line = line[len("@brief"):].strip()
        elif line.startswith("@"):
            continue
        if line:
            lines.append(line)
    return lines


def parse_stub() -> list[dict]:
    source = STUB.read_text(encoding="utf-8")
    classes = []
    for match in CLASS_RE.finditer(source):
        body_start = match.end()
        depth = 1
        i = body_start
        while depth > 0 and i < len(source):
            if source[i] == "{":
                depth += 1
            elif source[i] == "}":
                depth -= 1
            i += 1
        body = source[body_start:i - 1]

        doc = match.group("doc") or ""
        brief = clean_doc(doc)
        internal = "@internal" in doc

        methods = []
        for m in METHOD_RE.finditer(body):
            params = " ".join(m.group("params").split()).replace(", ", ",")
            ret = m.group("ret").strip()
            sig = f"{m.group('name')}({params})"
            if ret.startswith(":"):
                sig += ret
            if m.group("static"):
                sig = "static " + sig
            methods.append({
                "sig": sig,
                "doc": clean_doc(m.group("doc") or ""),
            })

        props = [m.group(1) for m in PROP_RE.finditer(body)]
        classes.append({
            "name": match.group("name"),
            "extends": match.group("extends").strip(),
            "doc": brief,
            "internal": internal,
            "methods": methods,
            "props": props,
        })
    return classes


def render(classes: list[dict]) -> str:
    out = [
        "# PHP API reference",
        "",
        "Generated from `php/stubs/cursestone.php` by `scripts/gen_api_docs.py`",
        "(never edited by hand). Every PHP plugin talks to the server through",
        "these classes; the `cs\\Plugin` base is what a plugin extends.",
        "",
    ]
    for cls in classes:
        title = cls["name"]
        if cls["extends"]:
            title += " " + cls["extends"].strip()
        out.append(f"## {title}")
        out.append("")
        for line in cls["doc"]:
            out.append(line)
        out.append("")
        if cls["internal"]:
            out.append("Marked `@internal`: the bridge glue, not part of the plugin API.")
            out.append("")
        for prop in cls["props"]:
            out.append(f"- public property `${prop}`")
        if cls["props"]:
            out.append("")
        for method in cls["methods"]:
            out.append("### `" + method["sig"] + "`")
            out.append("")
            for line in method["doc"]:
                out.append(line)
            out.append("")
    return "\n".join(out).rstrip() + "\n"


def main() -> int:
    text = render(parse_stub())
    if "--check" in sys.argv:
        if OUT.exists() and OUT.read_text(encoding="utf-8") == text:
            print("docs/php-api.md is up to date")
            return 0
        print("docs/php-api.md is stale: run scripts/gen_api_docs.py", file=sys.stderr)
        return 1
    OUT.write_text(text, encoding="utf-8")
    print(f"wrote {OUT.relative_to(ROOT)} ({len(text.splitlines())} lines)")
    return 0


if __name__ == "__main__":
    sys.exit(main())
