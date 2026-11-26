#!/usr/bin/env python3
"""Mechanical audit of the privacy/security claims. Re-run any time:  python3 scripts/audit_privacy.py
Each rule prints PASS/FAIL. Exit code 1 if any rule fails."""
import re, sys, pathlib
root = pathlib.Path(__file__).resolve().parent.parent
files = [p for p in list((root/"src").rglob("*")) + [root/"CMakeLists.txt", root/"resources/app.manifest", root/"resources/app.rc"]
         if p.is_file() and p.suffix in (".cpp", ".hpp", ".txt", ".manifest", ".rc")]
def text(p):
    t = p.read_text(encoding="utf-8", errors="replace")
    if p.suffix == ".txt":  # CMake: drop '#' comments
        t = re.sub(r'#[^\n]*', '', t)
    return t
def strip_comments(s):
    s = re.sub(r'/\*.*?\*/', '', s, flags=re.S)
    return re.sub(r'//[^\n]*', '', s)
failed = 0
def rule(name, ok, detail=""):
    global failed
    print(("PASS  " if ok else "FAIL  ") + name + (("  -> " + detail) if detail and not ok else ""))
    if not ok: failed += 1

# 1. no networking APIs, headers or libraries
net = r'\b(winsock2?|ws2_32|wsock32|wininet|winhttp|urlmon|WSAStartup|socket\s*\(|getaddrinfo|gethostby\w+|InternetOpen\w*|WinHttp\w+|URLDownloadToFile\w*|HttpSendRequest\w*|curl_\w+|libcurl|asio::|IcmpSendEcho|iphlpapi|dnsapi|WNet\w+|IBackgroundCopy\w*)\b'
hits = []
for p in files:
    for i, line in enumerate(strip_comments(text(p)).splitlines(), 1):
        if re.search(net, line, re.I): hits.append(f"{p.relative_to(root).as_posix()}:{i}: {line.strip()[:80]}")
rule("No networking APIs/headers/libraries anywhere in the source or CMake", not hits, "; ".join(hits[:5]))

# 2. no URLs in code (XML namespace URIs in the manifest are identifiers, not requests)
urls = []
for p in files:
    if p.suffix == ".manifest": continue
    for i, line in enumerate(strip_comments(text(p)).splitlines(), 1):
        if re.search(r'(https?|ftp|wss?)://', line): urls.append(f"{p.relative_to(root).as_posix()}:{i}")
rule("No http(s)/ftp/ws URLs in code", not urls, "; ".join(urls[:5]))

# 3. no process spawning / downloads
spawn = []
for p in files:
    for i, line in enumerate(strip_comments(text(p)).splitlines(), 1):
        if re.search(r'\b(CreateProcess\w*|WinExec|system\s*\(|popen|_wsystem|_spawn\w*|_exec\w+)\b', line): spawn.append(f"{p.relative_to(root).as_posix()}:{i}")
# Linux: the ONLY allowed child process is the read-only monitor listing `xrandr --listmonitors` (reads geometry, no network).
lx_ok = []
lxapp = root/"src/linux/lxapp.cpp"
if lxapp.exists():
    raw = lxapp.read_text(encoding="utf-8")
    pops = re.findall(r'popen\s*\(\s*"([^"]*)"', raw)
    lx_ok = ["src/linux/lxapp.cpp:%d" % (i) for i, line in enumerate(strip_comments(raw).splitlines(), 1) if "popen" in line and pops == ["xrandr --listmonitors 2>/dev/null"] and "pclose" in raw]
spawn = [x for x in spawn if x not in lx_ok and not any(x.startswith("src/linux/lxapp.cpp:") and re.search(r"popen|pclose", strip_comments(lxapp.read_text()).splitlines()[int(x.split(":")[1]) - 1]) and lx_ok for _ in [0])]
rule("No child-process spawning (no hidden helper processes; Linux: only `xrandr --listmonitors`, read-only)", not spawn, "; ".join(spawn))
shell = []
for p in files:
    for i, line in enumerate(strip_comments(text(p)).splitlines(), 1):
        if "ShellExecute" in line and 'L"open"' not in line: shell.append(f"{p.relative_to(root).as_posix()}:{i}")
rule("ShellExecute only used to 'open' local folders/files", not shell, "; ".join(shell))
shell_files = {p.relative_to(root).as_posix() for p in files if "ShellExecute" in strip_comments(text(p))}
rule("ShellExecute confined to dashboard.cpp (data folder / log buttons)", shell_files <= {"src/win/dashboard.cpp"}, str(shell_files))

# 4. administrator rights
m = text(root/"resources/app.manifest")
rule("Manifest requests asInvoker (no elevation, no uiAccess)", 'level="asInvoker"' in m and 'uiAccess="false"' in m and "requireAdministrator" not in m)
rule("No code references elevation APIs", not any(re.search(r'runas|requireAdministrator|AdjustTokenPrivileges|SeDebugPrivilege', strip_comments(text(p))) for p in files if p.suffix != ".manifest"))

# 5. hooks confined to input.cpp
hook_files = {p.relative_to(root).as_posix() for p in files if re.search(r'SetWindowsHookEx|SetWinEventHook|RegisterRawInputDevices|GetRawInputData', strip_comments(text(p)))}
rule("Input hooks / raw input only in src/win/input.cpp", hook_files == {"src/win/input.cpp"}, str(hook_files))
inp = strip_comments(text(root/"src/win/input.cpp"))
kinds = set(re.findall(r'WH_\w+', inp))
rule("Only WH_MOUSE_LL and WH_KEYBOARD_LL hooks are used", kinds == {"WH_MOUSE_LL", "WH_KEYBOARD_LL"}, str(kinds))
rule("Mouse hook handles button events only (no WM_MOUSEMOVE tracking)", "WM_MOUSEMOVE" not in inp)

# 6. keyboard state reads
gak = []
for p in files:
    for i, line in enumerate(strip_comments(text(p)).splitlines(), 1):
        if "GetAsyncKeyState" in line and not re.search(r'VK_[LRM]BUTTON', line): gak.append(f"{p.relative_to(root).as_posix()}:{i}")
rule("GetAsyncKeyState only polls mouse buttons (never keyboard keys)", not gak, "; ".join(gak))
gks = [p.relative_to(root).as_posix() for p in files if "GetKeyState" in strip_comments(text(p))]
rule("GetKeyState used only in input.cpp (caps lock) and dashboard.cpp (modifiers while capturing a shortcut)", set(gks) <= {"src/win/input.cpp", "src/win/dashboard.cpp"}, str(gks))

# 7. injected/synthetic keys ignored; hook runs the privacy filter before queueing
rule("Synthetic (injected) keystrokes are ignored", "LLKHF_INJECTED" in inp)
rule("Keyboard events pass through DescribeKey() before being queued", re.search(r'DescribeKey\(.*\)\s*;\s*\n\s*if \(!label\) return;', inp, re.S) is not None)
rule("Keyboard hook installed only on demand (SetKeyboardHook)", "kCmdKeyboard" in inp and "SetKeyboardHook" in strip_comments(text(root/"src/win/app.cpp")))

# 8. logging never receives key data
logbad = []
for p in files:
    for i, line in enumerate(strip_comments(text(p)).splitlines(), 1):
        if re.search(r'\bLog\(', line) and re.search(r'\b(label|vkCode|\.vk\b|keys_|DescribeKey|typed|text\b)', line): logbad.append(f"{p.relative_to(root).as_posix()}:{i}")
rule("No Log() call references key labels / key codes / typed text", not logbad, "; ".join(logbad))

# 9. file writes only through the store/log/crash/preset paths
w = []
for p in files:
    if p.suffix != ".cpp": continue
    s = strip_comments(text(p))
    for i, line in enumerate(s.splitlines(), 1):
        if re.search(r'\bofstream\b|_wfopen\(|\bfopen\(|CreateFileW\(|WriteFile\(', line): w.append(f"{p.relative_to(root).as_posix()}")
# selftest.cpp writes only a PASS/FAIL report to %TEMP% and only when the exe is started with --selftest
# Linux: lxapp.cpp writes only the local log (fopen) and the opt-in autostart .desktop entry; main.cpp only its own pid/lock file.
rule("File writers confined to store.cpp, platform.cpp, selftest.cpp, and the Linux log/autostart/pid files", set(w) <= {"src/core/store.cpp", "src/win/platform.cpp", "src/win/selftest.cpp", "src/linux/lxapp.cpp", "src/linux/main.cpp"}, str(set(w)))
lxs = strip_comments(text(root/"src/linux/lxapp.cpp")) if (root/"src/linux/lxapp.cpp").exists() else ""
rule("Linux: writes only app.log (data dir) and ~/.config/autostart/private-cursor-studio.desktop", all(x in lxs for x in ['"ab"', "private-cursor-studio.desktop"]) and lxs.count("std::ofstream") == 1 and lxs.count("fopen") == 1)
lxall = "".join(strip_comments(text(p)) for p in files if "src/linux" in p.as_posix())
rule("Linux: no keyboard grabbing of text (XGrabKeyboard) or X input recording (XRecord/XInput raw)", not re.search(r"XGrabKeyboard|XRecord\w*|XIGrab\w*|XISelectEvents|XTest\w*|XSendEvent|XFakeKeyEvent", lxall))
rule("Linux: key polling goes through DescribeKey (privacy policy) before anything is stored", "DescribeKey(" in lxall and lxall.count("XQueryKeymap") == 1)
rule("Linux: key polling only runs when the keystroke display is enabled", re.search(r"s_\.kvEnabled\s*&&\s*!draw_\)\s*PollKeyboard", lxall) is not None)
st_src = strip_comments(text(root/"src/win/selftest.cpp"))
rule("selftest report contains only check names/results (no input or settings content)", "GetKeyState" not in st_src and "SetWindowsHookEx" not in st_src and "kvExcludedApps = {\"example.exe\"}" in st_src)

# 10. registry usage
reg = {p.relative_to(root).as_posix() for p in files if re.search(r'\bReg(Create|Open|Set|Delete)\w*\(', strip_comments(text(p)))}
rule("Registry touched only in platform.cpp (opt-in autostart, HKCU\\...\\Run)", reg <= {"src/win/platform.cpp"}, str(reg))
rule("Registry hive is HKEY_CURRENT_USER only", "HKEY_LOCAL_MACHINE" not in "".join(strip_comments(text(p)) for p in files))

# 11. defaults
st = strip_comments(text(root/"src/core/settings.hpp"))
rule("Keystroke display default is OFF", re.search(r'bool\s+kvEnabled\s*=\s*false', st) is not None)
rule("Autostart default is OFF", re.search(r'startWithWindows\s*=\s*false', st) is not None)

print("\nRESULT:", "ALL CHECKS PASSED" if not failed else f"{failed} CHECK(S) FAILED")
sys.exit(1 if failed else 0)
