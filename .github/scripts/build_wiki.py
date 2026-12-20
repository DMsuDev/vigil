"""Build the GitHub wiki pages from the user guide in docs/.

Usage: build_wiki.py <output-dir>
"""

import posixpath
import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
BLOB_URL = "https://github.com/DMsuDev/vigil/blob/main/"
# Only .md and ../ targets, so C++ lambdas in code blocks, "[](const Event& e)", are left alone.
LINK = re.compile(r"\]\((\.\./[^)\s#]*|[^)\s#:]+\.md)(#[^)\s]*)?\)")


def rewrite(text, source, pages):
    """Point the relative links of `source` at wiki pages, or at GitHub for unpublished files."""

    def replace(match):
        target = posixpath.normpath(posixpath.join(posixpath.dirname(source), match[1]))
        if not (ROOT / target).exists():
            sys.exit(f"{source}: broken link to {match[1]}")
        return f"]({pages.get(target, BLOB_URL + target)}{match[2] or ''})"

    return LINK.sub(replace, text)


def main(out):
    sources = ["docs/getting-started.md"]
    sources += sorted(p.relative_to(ROOT).as_posix() for p in (ROOT / "docs/guide").glob("*.md"))
    pages = {s: Path(s).stem for s in sources}
    pages["docs/guide/README.md"] = "Home"
    if len(set(pages.values())) != len(pages):
        sys.exit("two docs map to the same wiki page name")

    out.mkdir(parents=True, exist_ok=True)
    for source, page in pages.items():
        text = rewrite((ROOT / source).read_text(encoding="utf-8"), source, pages)
        (out / f"{page}.md").write_text(text, encoding="utf-8", newline="\n")

    # The guide's "Contents" list is the single source of the page order.
    guide = (out / "Home.md").read_text(encoding="utf-8")
    contents = guide.split("## Contents", 1)[1].split("\n## ", 1)[0].strip()
    sidebar = f"- [Home](Home)\n- [Getting Started](getting-started)\n{contents}\n"
    (out / "_Sidebar.md").write_text(sidebar, encoding="utf-8", newline="\n")
    print(f"{len(pages)} pages written to {out}")


if __name__ == "__main__":
    main(Path(sys.argv[1]))
