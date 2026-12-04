#!/bin/bash
# writeup-pdf.sh -- turn WRITEUP-D5.md into WRITEUP-D5.pdf.
#
# Markdown -> HTML with the Python `markdown` package (installed into a
# throwaway virtual environment), then HTML -> PDF with headless Chrome.
#   bin/writeup-pdf.sh [input.md] [output.pdf]
set -eu

ROOT_DIR=$(git rev-parse --show-toplevel)
IN=${1:-${ROOT_DIR}/WRITEUP-D5.md}
OUT=${2:-${IN%.md}.pdf}
CHROME=${CHROME:-"/Applications/Google Chrome.app/Contents/MacOS/Google Chrome"}

WORK=$(mktemp -d)
trap 'rm -rf "${WORK}"' EXIT
python3 -m venv "${WORK}/venv"
"${WORK}/venv/bin/pip" install --quiet markdown

"${WORK}/venv/bin/python" - "${IN}" "${WORK}/page.html" <<'PY'
import sys, markdown
src, dst = sys.argv[1], sys.argv[2]
body = markdown.markdown(open(src).read(), extensions=["tables", "fenced_code"])
css = """
@page { size: letter; margin: 0.7in 0.75in; }
body { font: 10.5pt/1.45 -apple-system, "Helvetica Neue", Arial, sans-serif; color: #111; }
h1 { font-size: 17pt; margin: 0 0 4pt; }
h2 { font-size: 13pt; margin: 16pt 0 5pt; border-bottom: 1px solid #ccc; padding-bottom: 2pt; }
p, li { margin: 4pt 0; }
code { font: 9pt Menlo, monospace; background: #f3f3f3; padding: 0 2px; border-radius: 2px; }
pre { background: #f6f6f6; padding: 6pt 8pt; border-radius: 3px; overflow-x: auto; }
pre code { background: none; padding: 0; }
blockquote { margin: 6pt 0; padding-left: 10pt; border-left: 3px solid #bbb; color: #333; }
table { border-collapse: collapse; margin: 6pt 0; font-size: 9pt; width: 100%; }
th, td { border: 1px solid #ccc; padding: 3pt 5pt; vertical-align: top; }
th { background: #f0f0f0; text-align: left; }
tr { page-break-inside: avoid; }
"""
open(dst, "w").write(f"<!doctype html><html><head><meta charset='utf-8'>"
                     f"<style>{css}</style></head><body>{body}</body></html>")
PY

"${CHROME}" --headless --disable-gpu --no-pdf-header-footer \
  --print-to-pdf="${OUT}" "file://${WORK}/page.html" 2>/dev/null
echo "wrote ${OUT}"
