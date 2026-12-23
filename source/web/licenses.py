#!/usr/bin/env python3
"""Writes licenses.html. Run by the web build: licenses.py <Emscripten folder> <output file>

The license texts come from the libraries themselves, so they match the versions in the build.
"""

import re
import sys
from html import escape
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]

PAGE = '''<!DOCTYPE html>
<html lang="en">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width, initial-scale=1">
<title>Prismata: licenses</title>
<link rel="icon" href="asset/images/icons/resource/A.png">
<style>
    :root {{ color-scheme: dark; }}
    body {{ max-width: 720px; margin: 0 auto; padding: 20px; background: #161616; color: #ddd; font: 16px/1.5 system-ui, sans-serif; }}
    a {{ color: #7ab5f5; }}
    pre {{ padding: 12px; border: 1px solid #555; border-radius: 4px; font-size: 13px; white-space: pre-wrap; }}
</style>
</head>
<body>
<h1>Licenses</h1>

<h2>Prismata AI</h2>
<p>{prismata}. The <a href="https://github.com/davechurchill/PrismataAI">original project</a> is a desktop program. This version is <a href="https://github.com/melvinzhang/PrismataAI/tree/web">modified</a> to run in the browser.</p>
<p>Both are licensed under a <a href="https://creativecommons.org/licenses/by-nc-sa/2.5/ca/">Creative Commons Attribution-NonCommercial-ShareAlike 2.5 Canada License</a>.</p>

<h2>Libraries</h2>
<p>These are under the MIT license below:</p>
<ul>
{libraries}
</ul>
<pre>{mit}</pre>
<p>The C++ standard library is from the <a href="https://llvm.org">LLVM Project</a>, under the <a href="{llvm_url}">{llvm_license}</a>.</p>

<h2>musl</h2>
<p>The C standard library is <a href="https://musl.libc.org">musl</a>, as modified by Emscripten:</p>
<pre>{musl}</pre>
</body>
</html>
'''


COPYRIGHT = r'^\W*(Copyright [^\n]*)'
MIT = r'^(Permission is hereby granted.*)'


def fail(message):
    sys.exit(f'licenses.py: {message}')


def read(path):
    if not path.is_file():
        fail(f'{path} is missing')
    return path.read_text(encoding='utf-8')


def find(pattern, text, source):
    """The group in pattern, or an error if a library's files have changed."""
    match = re.search(pattern, text, re.MULTILINE | re.DOTALL)
    if not match:
        fail(f'no match for {pattern!r} in {source}')
    return match.group(1).strip()


def words(text):
    """The text without differences in line breaks and quotes."""
    return text.replace('“', '"').replace('”', '"').split()


def vendored():
    """(name, url, copyright, license text) of each library in vendor/*.txt."""
    folder = ROOT / 'source/web/vendor'
    for script in sorted(folder.glob('*.js')):
        source = script.with_suffix('.txt')
        # text before the first heading, then name, section, name, section...
        parts = re.split(r'^(\S+) license:\n', read(source), flags=re.MULTILINE)
        if len(parts) < 3:
            fail(f'no "<name> license:" line in {source}')
        for name, section in zip(parts[1::2], parts[2::2]):
            where = f'{source}, {name}'
            yield (name, find(r'\A(https://\S+)$', section, where),
                   find(COPYRIGHT, section, where), find(MIT, section, where))


def main():
    emscripten, output = Path(sys.argv[1]), Path(sys.argv[2])

    def notice(path, pattern=COPYRIGHT):
        return find(pattern, read(path), path)

    vendor = list(vendored())
    # its license.txt also has the licenses of parts that aren't used here
    rapidjson = ROOT / 'source/rapidjson/license.txt'
    vendor.append(('RapidJSON', 'https://rapidjson.org', notice(rapidjson),
                   notice(rapidjson, r'^Terms of the MIT License:.*?^(Permission is hereby granted.*)')))

    mit = vendor[0][3]
    for name, _, _, text in vendor:
        if words(text) != words(mit):
            fail(f'the license of {name} is not the MIT license, so it needs its own section')

    libraries = [entry[:3] for entry in vendor] + [
        # not every Emscripten package includes its LICENSE file, but this is part of prismata.js
        ('Emscripten', 'https://emscripten.org', notice(emscripten / 'src/preamble.js')),
    ]
    llvm = emscripten / 'system/lib/libcxx/src/string.cpp'

    page = PAGE.format(
        prismata=escape(notice(ROOT / 'LICENSE')),
        libraries='\n'.join(
            f'    <li><a href="{escape(url)}">{escape(name)}</a>: {escape(line)}</li>'
            for name, url, line in libraries),
        mit=escape(mit, quote=False),
        llvm_license=escape(notice(llvm, r'under the (Apache License[^\n]*?)\.?$')),
        llvm_url=escape(notice(llvm, r'See (https://\S+)')),
        musl=escape(read(emscripten / 'system/lib/libc/musl/COPYRIGHT').strip(), quote=False),
    )
    output.write_text(page, encoding='utf-8')


if __name__ == '__main__':
    main()
