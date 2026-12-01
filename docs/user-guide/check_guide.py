"""Checks docs/user-guide/USER_GUIDE.md: every image exists and is used, every internal link resolves.

Usage (from the repository root):  python docs/user-guide/check_guide.py
Exits with status 1 if anything is wrong.
"""
import os
import re
import sys

here = os.path.dirname(os.path.abspath(__file__))
guide = os.path.join(here, "USER_GUIDE.md")
text = open(guide, encoding="utf-8").read()
problems = []

# Images: every reference exists, and every PNG in images/ is referenced.
refs = re.findall(r"!\[[^\]]*\]\(([^)]+)\)", text)
for r in sorted(set(refs)):
    if not os.path.exists(os.path.join(here, r)):
        problems.append("missing image: " + r)
on_disk = {"images/" + f for f in os.listdir(os.path.join(here, "images")) if f.endswith(".png")}
for f in sorted(on_disk - set(refs)):
    problems.append("image not used in the guide: " + f)
for r in refs:
    alt = re.search(r"!\[([^\]]*)\]\(" + re.escape(r) + r"\)", text).group(1)
    if not alt.strip():
        problems.append("image without alt text: " + r)

# Internal links: GitHub-style heading anchors.
def slug(heading):
    s = re.sub(r"[*`]", "", heading).strip().lower()
    s = re.sub(r"[^\w\- ]", "", s)
    return s.replace(" ", "-")

anchors, in_code = set(), False
for line in text.splitlines():
    if line.startswith("```"):
        in_code = not in_code
    m = None if in_code else re.match(r"^#{1,6}\s+(.*)$", line)
    if m:
        anchors.add(slug(m.group(1)))
for link in sorted(set(re.findall(r"\]\(#([^)]+)\)", text))):
    if link not in anchors:
        problems.append("broken link: #" + link)

# Relative links to other files.
for link in sorted(set(re.findall(r"\]\(((?!#|https?:|images/)[^)]+)\)", text))):
    if not os.path.exists(os.path.join(here, link.split("#")[0])):
        problems.append("broken file link: " + link)

print(f"{len(refs)} image references, {len(on_disk)} images on disk, {len(anchors)} headings")
for p in problems:
    print("PROBLEM:", p)
print("OK" if not problems else f"{len(problems)} problem(s)")
sys.exit(1 if problems else 0)
