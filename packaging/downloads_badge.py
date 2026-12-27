#!/usr/bin/env python3
"""Write a self-contained SVG downloads badge using the GitHub Releases API.

Shields.io's all-time GitHub downloads badge has to page through every release
using its shared token pool and frequently times out or shows "invalid". This
script computes the same total with the repository's own GITHUB_TOKEN (or
anonymously when run locally) and writes a static SVG into the repository, so
the README badge does not depend on a third-party service being healthy.

On an API failure the script exits non-zero without touching the existing SVG,
keeping the last known count visible.
"""

import json
import os
import sys
import urllib.error
import urllib.request

REPO = os.environ.get("LUCIDGRASP_REPO_SLUG", "dialga-cmd/LucidGrasp")
API = f"https://api.github.com/repos/{REPO}/releases?per_page=100"


def fetch_releases():
    releases = []
    url = API
    while url:
        request = urllib.request.Request(
            url,
            headers={
                "Accept": "application/vnd.github+json",
                "User-Agent": "LucidGrasp-downloads-badge",
                **(
                    {"Authorization": f"Bearer {os.environ['GITHUB_TOKEN']}"}
                    if os.environ.get("GITHUB_TOKEN")
                    else {}
                ),
            },
        )
        with urllib.request.urlopen(request, timeout=20) as response:
            batch = json.load(response)
            if not isinstance(batch, list):
                raise RuntimeError("unexpected GitHub API response")
            releases.extend(batch)
            link = response.headers.get("Link", "")
            url = None
            for part in link.split(","):
                segment = part.strip()
                if segment.endswith('rel="next"') and segment.startswith("<"):
                    url = segment[1 : segment.index(">")]
                    break
    return releases


def format_count(total):
    if total < 1000:
        return str(total)
    value = f"{total / 1000:.1f}".rstrip("0").rstrip(".")
    return f"{value}k"


def render_svg(label, value):
    # Shields.io flat style: #555 label, #4c1 brightgreen value.
    left = len(label) * 7 + 14
    right = len(value) * 7 + 14
    width = left + right
    escaped = (
        label.replace("&", "&amp;")
        .replace("<", "&lt;")
        .replace(">", "&gt;")
        .replace('"', "&quot;")
    )
    return (
        '<svg xmlns="http://www.w3.org/2000/svg" width="%d" height="20" '
        'role="img" aria-label="%s: %s">\n'
        "  <title>%s: %s</title>\n"
        "  <linearGradient id=\"s\" x2=\"0\" y2=\"100%%\">\n"
        "    <stop offset=\"0\" stop-color=\"#bbb\" stop-opacity=\".1\"/>\n"
        "    <stop offset=\"1\" stop-opacity=\".1\"/>\n"
        "  </linearGradient>\n"
        "  <clipPath id=\"r\">\n"
        "    <rect width=\"%d\" height=\"20\" rx=\"3\" fill=\"#fff\"/>\n"
        "  </clipPath>\n"
        "  <g clip-path=\"url(#r)\">\n"
        "    <rect width=\"%d\" height=\"20\" fill=\"#555\"/>\n"
        "    <rect x=\"%d\" width=\"%d\" height=\"20\" fill=\"#4c1\"/>\n"
        "    <rect width=\"%d\" height=\"20\" fill=\"url(#s)\"/>\n"
        "  </g>\n"
        "  <g fill=\"#fff\" text-anchor=\"middle\" "
        "font-family=\"Verdana,Geneva,DejaVu Sans,sans-serif\" "
        "text-rendering=\"geometricPrecision\" font-size=\"11\">\n"
        "    <text x=\"%s\" y=\"14\">%s</text>\n"
        "    <text x=\"%s\" y=\"14\">%s</text>\n"
        "  </g>\n"
        "</svg>\n"
    ) % (
        width,
        escaped,
        value,
        escaped,
        value,
        width,
        left,
        left,
        right,
        width,
        left / 2,
        escaped,
        left + right / 2,
        value,
    )


def main():
    if len(sys.argv) != 2:
        print("usage: downloads_badge.py <output.svg>", file=sys.stderr)
        return 2
    try:
        releases = fetch_releases()
        total = sum(
            asset.get("download_count", 0)
            for release in releases
            for asset in release.get("assets", [])
        )
    except (urllib.error.URLError, RuntimeError, ValueError, KeyError) as exc:
        print(f"could not fetch release downloads: {exc}", file=sys.stderr)
        return 1

    path = sys.argv[1]
    parent = os.path.dirname(path)
    if parent:
        os.makedirs(parent, exist_ok=True)
    with open(path, "w", encoding="utf-8") as out:
        out.write(render_svg("downloads", format_count(total)))
    print(f"wrote {path}: {total} downloads ({format_count(total)})")
    return 0


if __name__ == "__main__":
    sys.exit(main())
