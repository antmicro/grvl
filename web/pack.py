#!/usr/bin/env python3
# Copyright 2027 Antmicro <antmicro.com>
#
# Licensed under the Apache License, Version 2.0 (the "License");
# you may not use this file except in compliance with the License.
# You may obtain a copy of the License at
#
#     http://www.apache.org/licenses/LICENSE-2.0
#
# Unless required by applicable law or agreed to in writing, software
# distributed under the License is distributed on an "AS IS" BASIS,
# WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
# See the License for the specific language governing permissions and
# limitations under the License.
#
# SPDX-License-Identifier: Apache-2.0

"""Packs a page that uses grvl.js, with everything it loads, into one HTML file.

The result needs no server: it also works when it is opened from a disk.
"""

import argparse
import base64
import gzip
import json
import os
import re
from html import unescape
from pathlib import Path

INCLUDE = re.compile(r"""<(?:xi:include\b[^>]*?\shref|script\b[^>]*?\ssrc)\s*=\s*["']([^"']+)["']""")

# A path in a script, such as the src of a font
ASSET = re.compile(r"""["']([^"'<>]+\.(?:ttf|gbf|png|jpe?g|gif|bmp)(?:\.gz)?)["']""", re.IGNORECASE)


def encode(data):
    return base64.b64encode(gzip.compress(data, mtime=0)).decode()


def is_local(path):
    return not re.match(r"^([a-z]+:|/)", path, re.IGNORECASE)


def collect(page, html):
    """Finds the files next to the page, and what its XML includes from other directories."""
    root = page.parent
    files = {}
    queue = [path for path in sorted(root.rglob("*")) if path.is_file() and path.suffix != ".html"]
    queue += [root / path for path in INCLUDE.findall(unescape(html)) if is_local(path)] # also XML in the page
    while queue:
        path = queue.pop()
        name = Path(os.path.relpath(path, root)).as_posix()
        if name in files:
            continue
        data = path.read_bytes()
        files[name] = encode(data)
        if path.suffix == ".xml":
            source = re.sub(r"<!--.*?-->", "", data.decode(), flags=re.DOTALL)
            includes = [path.parent / include for include in INCLUDE.findall(source)]
            queue += [include for include in includes if include.is_file()]
    return files


def pack(page):
    html = page.read_text(encoding="utf-8")
    files = collect(page, html)

    def script(match):
        path = match.group(1)
        if not is_local(path):
            return match.group(0)
        file = page.parent / path
        source = file.read_text(encoding="utf-8")
        files.pop(path, None)
        if file.name == "grvl.js":
            files["grvl.wasm"] = encode(file.with_suffix(".wasm").read_bytes())
            source += "\nObject.assign(grvl.files, @files@);\n"
        return "<script>\n" + source.replace("</script", "<\\/script") + "</script>"

    def style(match):
        path = match.group(1)
        files.pop(path, None)
        return "<style>\n" + (page.parent / path).read_text(encoding="utf-8") + "</style>"

    html = re.sub(r"""<script src="([^"]+)"></script>""", script, html)
    for path in ASSET.findall(html):
        file = page.parent / path
        if is_local(path) and file.is_file():
            files.setdefault(Path(os.path.normpath(path)).as_posix(), encode(file.read_bytes()))
    html = re.sub(r"""<link rel="stylesheet" href="([^":]+)">""", style, html)
    if "@files@" not in html:
        raise SystemExit(f"{page}: no <script src=\".../grvl.js\"></script>")
    return html.replace("@files@", json.dumps(files, indent=0))


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("page", type=Path, help="HTML file that loads grvl.js with a <script>, next to grvl.wasm")
    parser.add_argument("output", type=Path)
    arguments = parser.parse_args()
    arguments.output.write_text(pack(arguments.page), encoding="utf-8")


if __name__ == "__main__":
    main()
