#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""MANUAL.md -> docs/FM-202_manual.pdf. Needs: pip install markdown, and Google Chrome or Chromium."""
import re, shutil, subprocess, tempfile
from pathlib import Path
import markdown
R = Path(__file__).resolve().parents[1]; OUT = R / "docs/FM-202_manual.pdf"
md = (R / "MANUAL.md").read_text()
md = md.replace("[release folder](release)", "**release** folder of the FM-202 repository")
def slug(v, sep): return re.sub(r"[^\w\- ]", "", v.lower()).strip().replace(" ", "-")   # as GitHub makes them
h = markdown.markdown(md, extensions=["tables", "fenced_code", "toc", "sane_lists"], extension_configs={"toc": {"slugify": slug}})
h = re.sub(r"<thead>\s*<tr>\s*(<th></th>\s*)+</tr>\s*</thead>", "", h)
h = re.sub(r'(<h3[^>]*>.*?</h3>)\s*<p>(<img[^>]*>)</p>\s*(<table>.*?</table>)', r'<section class="ctl">\1<div class="row"><div class="pic">\2</div>\3</div></section>', h, flags=re.S)
css = """@page{size:Letter;margin:17mm 17mm 18mm}
*{box-sizing:border-box}body{font:10.8pt/1.45 'DejaVu Sans','Helvetica Neue',Arial,sans-serif;font-family:'Liberation Sans',Arial,sans-serif;color:#23231f;margin:0}
h1{font-size:30pt;margin:0 0 2mm;letter-spacing:-.3pt;border-bottom:3px solid #ff9628;padding-bottom:3mm}
h2{font-size:18pt;margin:9mm 0 3mm;border-bottom:2px solid #ff9628;padding-bottom:1mm;break-after:avoid}
h3{font-size:13pt;margin:6mm 0 2mm;break-after:avoid}p,li{orphans:3;widows:3}
a{color:#1c5f9e;text-decoration:none}img{image-rendering:pixelated;border-radius:2px;margin-right:2mm;width:50mm;height:auto}
table{break-inside:avoid;border-collapse:collapse;width:100%;margin:2mm 0 4mm;font-size:10pt}th{background:#4e4e49;color:#fff;text-align:left;font-weight:600}
td,th{padding:1.25mm 2.4mm;border-bottom:1px solid #d2d2c8;vertical-align:top}tr{break-inside:avoid}td:first-child{white-space:nowrap}
thead{display:table-header-group}pre{background:#efefe8;border-left:3px solid #2874b8;padding:2.5mm 3.5mm;break-inside:avoid;font-size:9.6pt}
code{font-family:'Liberation Mono',monospace;font-size:.93em}hr{border:0;border-top:1px solid #bbb;margin:4mm 0 2mm}
p:has(+pre),p:has(+table),p:has(+p>img:first-child){break-after:avoid}h2[id^="5-"],h2[id^="6-"],h2[id^="7-"]{break-before:page;margin-top:0}
.ctl{break-inside:avoid}.row{display:flex;gap:5mm;align-items:flex-start}.pic{flex:0 0 46mm}.pic img{width:46mm;margin-top:2mm}.row table{flex:1}
.wrap td:first-child{white-space:normal;width:32%}"""
h = re.sub(r"(<h2 id=\"10-[^>]*>.*?</h2>\s*)<table>", r'\1<table class="wrap">', h, flags=re.S)
h = f'<!doctype html><html lang="en"><meta charset="utf-8"><title>FM-202 manual</title><base href="{R.as_uri()}/"><style>{css}</style><body>{h}</body></html>'
chrome = next(c for c in map(shutil.which, ("google-chrome", "chromium", "chromium-browser")) if c)
with tempfile.TemporaryDirectory() as d:
    p = Path(d) / "m.html"; p.write_text(h)
    foot = '<div style="font:8px sans-serif;width:100%;text-align:center;color:#777"><span class="pageNumber"></span></div>'
    try:
        from playwright.sync_api import sync_playwright
        with sync_playwright() as w:
            b = w.chromium.launch(executable_path=chrome, args=["--no-sandbox"]); g = b.new_page(); g.goto(p.as_uri())
            g.pdf(path=str(OUT), prefer_css_page_size=True, print_background=True, display_header_footer=True, header_template="<span></span>", footer_template=foot, tagged=True, outline=True); b.close()
    except ImportError:
        subprocess.run([chrome, "--headless", "--no-sandbox", "--no-pdf-header-footer", f"--print-to-pdf={OUT}", p.as_uri()], check=True)
print(OUT)
