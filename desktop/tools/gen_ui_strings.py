#!/usr/bin/env python3
"""Writes desktop/src/ui_strings.h: the Steam Deck launcher's texts in English and Portuguese,
taken from the Android app's strings (so both look and read the same) plus
desktop/assets/strings-desktop.xml (texts only the Deck has, or its own wording).

Android's %1$s / %2$d become %s / %d (the arguments keep their order), <b> marks are
dropped, and \\' \\" \\n are unescaped. Run it again after changing any of those files:

    python3 desktop/tools/gen_ui_strings.py
"""
import html
import os
import re

DESK = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
ROOT = os.path.dirname(DESK)
RES = os.path.join(ROOT, "android", "app", "src", "main", "res")


def clean(s):
    s = re.sub(r"</?b>", "", s)
    s = html.unescape(s)
    s = s.replace("\\'", "'").replace('\\"', '"').replace("\\n", "\n")
    s = re.sub(r"%(\d+)\$([sd])", r"%\2", s)
    return s.strip()


def android(path):
    text = open(path, encoding="utf-8").read()
    return {k: clean(v) for k, v in re.findall(r'<string name="([^"]+)"[^>]*>(.*?)</string>', text, re.S)}


def c_string(s):
    out = s.replace("\\", "\\\\").replace('"', '\\"').replace("\n", "\\n")
    return '"' + out + '"'


def main():
    en = android(os.path.join(RES, "values", "strings.xml"))
    pt = android(os.path.join(RES, "values-pt", "strings.xml"))
    names = list(en)
    desk = open(os.path.join(DESK, "assets", "strings-desktop.xml"), encoding="utf-8").read()
    for name, e, p in re.findall(r'<string name="([^"]+)"><en>(.*?)</en><pt>(.*?)</pt></string>', desk, re.S):
        if name not in en:
            names.append(name)
        en[name] = clean(e)
        pt[name] = clean(p)
    lines = [
        "// The menus' texts (English, Portuguese): made by desktop/tools/gen_ui_strings.py from the Android",
        "// app's strings.xml and desktop/assets/strings-desktop.xml. Don't edit: change those and run it.",
        "#ifndef TG_UI_STRINGS_H",
        "#define TG_UI_STRINGS_H",
        "",
        "enum {",
    ]
    lines += ["  S_%s," % n for n in names]
    lines += ["  S_COUNT", "};", "", "static const char* const kUiStrings[S_COUNT][2] = {"]
    for n in names:
        lines.append("  {%s, %s}," % (c_string(en[n]), c_string(pt.get(n, en[n]))))
    lines += ["};", "", "#endif", ""]
    with open(os.path.join(DESK, "src", "ui_strings.h"), "w", encoding="utf-8") as f:
        f.write("\n".join(lines))
    print("%d strings" % len(names))


if __name__ == "__main__":
    main()
