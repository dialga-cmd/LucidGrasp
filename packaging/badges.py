#!/usr/bin/env python3
"""Generate self-contained SVG badges for the LucidGrasp README.

Shields.io's live GitHub endpoints frequently return 520/524/525 or "invalid",
so every badge shown in README.md is rendered locally from the GitHub API
(dynamic badges) or from constants below (static badges) and committed into
docs/badges/. The README therefore has no third-party image dependency.

On an API failure the script exits non-zero without touching existing SVGs,
keeping the last known values visible.
"""

import json
import os
import sys
import urllib.error
import urllib.request

REPO = os.environ.get("LUCIDGRASP_REPO_SLUG", "dialga-cmd/LucidGrasp")
API = f"https://api.github.com/repos/{REPO}"

STATIC_BADGES = {
    "license": ("license", "MIT", "#007ec6"),
    "platforms": ("platforms", "Linux · Windows · macOS", "#4c1"),
    "stack": ("stack", "C++ · Qt6 · OpenCV", "#555"),
}


def fetch_json(path):
    url = path if path.startswith("https://") else f"{API}/{path.lstrip('/')}"
    headers = {
        "Accept": "application/vnd.github+json",
        "User-Agent": "LucidGrasp-badges",
    }
    if os.environ.get("GITHUB_TOKEN"):
        headers["Authorization"] = f"Bearer {os.environ['GITHUB_TOKEN']}"
    request = urllib.request.Request(url, headers=headers)
    with urllib.request.urlopen(request, timeout=20) as response:
        return json.load(response), response.headers.get("Link", "")


def fetch_all_releases():
    releases = []
    url = "releases?per_page=100"
    while url:
        batch, link = fetch_json(url)
        if not isinstance(batch, list):
            raise RuntimeError("unexpected GitHub API response for releases")
        releases.extend(batch)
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


def text_width(text):
    # Approximate Verdana 11px advance; narrow punctuation is tighter.
    return 14 + sum(4 if ch in " ·.,:'|" else 7 for ch in text)


def render_svg(label, value, color):
    left = text_width(label)
    right = text_width(value)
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
        '  <linearGradient id="s" x2="0" y2="100%%">\n'
        '    <stop offset="0" stop-color="#bbb" stop-opacity=".1"/>\n'
        '    <stop offset="1" stop-opacity=".1"/>\n'
        "  </linearGradient>\n"
        '  <clipPath id="r">\n'
        '    <rect width="%d" height="20" rx="3" fill="#fff"/>\n'
        "  </clipPath>\n"
        '  <g clip-path="url(#r)">\n'
        '    <rect width="%d" height="20" fill="#555"/>\n'
        '    <rect x="%d" width="%d" height="20" fill="%s"/>\n'
        '    <rect width="%d" height="20" fill="url(#s)"/>\n'
        "  </g>\n"
        '  <g fill="#fff" text-anchor="middle" '
        'font-family="Verdana,Geneva,DejaVu Sans,sans-serif" '
        'text-rendering="geometricPrecision" font-size="11">\n'
        '    <text x="%s" y="14">%s</text>\n'
        '    <text x="%s" y="14">%s</text>\n'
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
        color,
        width,
        left / 2,
        escaped,
        left + right / 2,
        value,
    )


def dynamic_badges():
    releases = fetch_all_releases()
    published = [
        r for r in releases if not r.get("draft") and not r.get("prerelease")
    ]
    total = sum(
        asset.get("download_count", 0)
        for release in releases
        for asset in release.get("assets", [])
    )
    latest = published[0]["tag_name"] if published else "unknown"

    runs, _ = fetch_json("actions/runs?per_page=30&branch=main")
    main_run = next(
        (r for r in runs.get("workflow_runs", []) if r.get("status") == "completed"),
        None,
    )
    if main_run is None:
        status, color = "pending", "#dfb317"
    else:
        conclusion = main_run.get("conclusion")
        if conclusion == "success":
            status, color = "passing", "#4c1"
        elif conclusion in ("failure", "timed_out"):
            status, color = "failing", "#e05d44"
        else:
            status, color = "unknown", "#9f9f9f"

    return {
        "downloads": ("downloads", format_count(total), "#4c1"),
        "release": ("release", latest, "#007ec6"),
        "build": ("build", status, color),
    }


def main():
    if len(sys.argv) != 2:
        print("usage: badges.py <output-dir>", file=sys.stderr)
        return 2
    try:
        badges = dynamic_badges()
    except (urllib.error.URLError, RuntimeError, ValueError, KeyError) as exc:
        print(f"could not fetch GitHub data: {exc}", file=sys.stderr)
        return 1
    badges.update(STATIC_BADGES)

    out_dir = sys.argv[1]
    os.makedirs(out_dir, exist_ok=True)
    for name, (label, value, color) in badges.items():
        path = os.path.join(out_dir, f"{name}.svg")
        with open(path, "w", encoding="utf-8") as out:
            out.write(render_svg(label, value, color))
        print(f"wrote {path}: {label}: {value}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
