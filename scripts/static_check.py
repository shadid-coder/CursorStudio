#!/usr/bin/env python3
"""Cheap static sanity checks for the Windows layer (which can only be compiled on Windows).
 1. brace/paren/bracket balance per file (ignoring strings/comments)
 2. every non-inline member function declared in a header has a definition in the matching .cpp
 3. every `Class::method(` definition in a .cpp has a declaration in the header
Exit code 1 on any finding."""
import re, sys, pathlib
root = pathlib.Path(__file__).resolve().parent.parent / "src"
bad = 0

def strip(src):
    src = re.sub(r'//[^\n]*', '', src)
    src = re.sub(r'/\*.*?\*/', '', src, flags=re.S)
    src = re.sub(r'R"\((.*?)\)"', '""', src, flags=re.S)
    src = re.sub(r'"(\\.|[^"\\\n])*"', '""', src)
    src = re.sub(r"'(\\.|[^'\\\n])'", "''", src)
    return src

for f in sorted(root.rglob("*.[ch]pp")):
    s = strip(f.read_text(encoding="utf-8"))
    for o, c in ("{}", "()", "[]"):
        if s.count(o) != s.count(c):
            print(f"UNBALANCED {o}{c} in {f.relative_to(root)}: {s.count(o)} vs {s.count(c)}"); bad += 1

pairs = [("win/app.hpp","win/app.cpp","App"),("win/overlay.hpp","win/overlay.cpp","Overlay"),
         ("win/input.hpp","win/input.cpp","InputThread"),("win/ui.hpp","win/ui.cpp","Ui"),
         ("win/dashboard.hpp","win/dashboard.cpp","Dashboard"),
         ("win/engine.hpp","win/engine.cpp","Engine"),("win/sprite.hpp","win/sprite.cpp","Sprite"),
         ("linux/lxapp.hpp","linux/lxapp.cpp","LxApp"),("linux/xsprite.hpp","linux/xsprite.cpp","XSprite"),("linux/panel.hpp","linux/panel.cpp","Panel")]
for h, c, cls in pairs:
    hs = strip((root/h).read_text(encoding="utf-8")); cs = strip((root/c).read_text(encoding="utf-8"))
    m = re.search(r'class\s+'+cls+r'\b[^{;]*\{(.*?)\n\};', hs, flags=re.S)
    body = m.group(1)
    # drop inline bodies
    depth = 0; flat = []
    for ch in body:
        if ch == '{': depth += 1
        elif ch == '}': depth -= 1
        elif depth == 0: flat.append(ch)
    flat = ''.join(flat)
    decls = set(re.findall(r'(?:^|[\s\*&>])(~?[A-Za-z_]\w*)\s*\([^;{}]*\)\s*(?:const)?\s*(?:override)?\s*(?:=\s*(?:default|delete))?\s*;', flat, flags=re.M))
    defs = set(re.findall(cls + r'::(~?[A-Za-z_]\w*)\s*\(', cs))
    skip = {cls, 'if', 'for', 'while', 'switch', 'return', 'sizeof', 'static_assert', 'decltype'}
    for d in sorted(decls - defs - skip):
        if d.startswith('~') or ('~'+d) in body and False: continue
        # inline definitions in header appear as "name(...) {" and were stripped by depth; accept if present in raw header with a body
        if re.search(r'\b'+re.escape(d)+r'\s*\([^;{}]*\)\s*(?:const)?\s*\{', body): continue
        print(f"DECLARED BUT NOT DEFINED: {cls}::{d}"); bad += 1
    for d in sorted(defs - decls):
        if d.startswith('~') and d in body: continue
        if re.search(r'\b'+re.escape(d)+r'\s*\(', body): continue
        print(f"DEFINED BUT NOT DECLARED: {cls}::{d}"); bad += 1

print("static check:", "FAILED" if bad else "ok", f"({bad} finding(s))")
sys.exit(1 if bad else 0)
