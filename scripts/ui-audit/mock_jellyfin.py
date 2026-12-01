#!/usr/bin/env python3
"""Deterministic mock Jellyfin server for the PS4flix UI capture job.

The desktop build cannot show Home, Movies or Shows without a library, and CI has
no real server. This serves just enough of the Jellyfin API for the app to log in,
list sections and page a grid, with fixed ids so screenshots are comparable
between runs.

Design rules:
  * anything unknown answers an empty, well-formed reply instead of 404, so the
    UI never hangs on a missing endpoint while a scenario is being driven;
  * every request is appended to MOCK_LOG (default /tmp/mock-jellyfin.log) so the
    captured job also documents the request lifecycle the UI actually exercised;
  * MOCK_HANG may name a path fragment that the server never answers, to test
    that a single stalled provider cannot freeze browsing.

Usage: python3 mock_jellyfin.py [port]   (default 8096)
"""

import hashlib
import json
import os
import struct
import sys
import time
import urllib.parse
import zlib
from functools import lru_cache
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer

PORT = int(sys.argv[1]) if len(sys.argv) > 1 else 8096
LOG = os.environ.get("MOCK_LOG", "/tmp/mock-jellyfin.log")
HANG = os.environ.get("MOCK_HANG", "")
DELAY = float(os.environ.get("MOCK_DELAY", "0"))

@lru_cache(maxsize=32)
def poster(item_id):
    """Distinct 2:3 synthetic artwork for image decoding and crop checks."""
    width, height = 96, 144
    seed = hashlib.sha256(item_id.encode()).digest()

    def chunk(kind, data):
        return struct.pack(">I", len(data)) + kind + data + struct.pack(">I", zlib.crc32(kind + data))

    pixels = bytearray()
    for y in range(height):
        pixels.append(0)  # PNG scanline filter
        for x in range(width):
            band = 35 if (x // 24 + y // 24) % 2 else 0
            pixels.extend(25 + (channel % 170) + band for channel in seed[:3])
    return (b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", width, height, 8, 2, 0, 0, 0))
            + chunk(b"IDAT", zlib.compress(pixels)) + chunk(b"IEND", b""))


MOVIES = [
    ("mv-1", "Arrival", 2016, "A linguist is recruited to talk to visitors."),
    ("mv-2", "Blade Runner 2049", 2017, "A young blade runner unearths a secret."),
    ("mv-3", "Children of Men", 2006, "A world without children finds hope."),
    ("mv-4", "Dune: Part Two", 2024, "Paul Atreides unites with the Fremen."),
    ("mv-5", "Heat", 1995, "A detective and a thief circle each other."),
    ("mv-6", "Interstellar", 2014, "Explorers travel through a wormhole."),
    ("mv-7", "Mad Max: Fury Road", 2015, "A chase across a wasteland."),
    ("mv-8", "The Batman", 2022, "A masked vigilante follows a trail."),
]

SHOWS = [
    ("sh-1", "Andor", 2022, "A thief becomes a rebel."),
    ("sh-2", "The Last of Us", 2023, "A smuggler escorts a girl."),
    ("sh-3", "Severance", 2022, "Office workers split their memories."),
    ("sh-4", "Fallout", 2024, "A vault dweller reaches the surface."),
]

SECTIONS = [
    {"Id": "lib-movies", "Name": "Movies", "CollectionType": "movies", "Type": "CollectionFolder"},
    {"Id": "lib-shows", "Name": "TV Shows", "CollectionType": "tvshows", "Type": "CollectionFolder"},
]


def item(kind, ident, name, year, overview, index=0):
    is_show = kind == "show"
    return {
        "Id": ident,
        "Name": name,
        "Type": "Series" if is_show else "Movie",
        "ProductionYear": year,
        "Overview": overview,
        "RunTimeTicks": 0 if is_show else 7_200_000_000,
        "OfficialRating": "PG-13",
        "CommunityRating": 7.9,
        "ImageTags": {"Primary": "tag" + ident},
        "BackdropImageTags": ["tag" + ident],
        "MediaSources": []
        if is_show
        else [
            {
                "Id": "ms-" + ident,
                "Name": "1080p H264",
                "Container": "mkv",
                "Size": 8_000_000_000,
                "MediaStreams": [
                    {"Type": "Video", "Height": 1080, "Codec": "h264"},
                    {"Type": "Audio", "Codec": "aac", "Language": "eng", "DisplayTitle": "English AAC"},
                ],
            }
        ],
        "UserData": {"PlayedPercentage": 0, "PlaybackPositionTicks": 0, "IsFavorite": index == 0},
    }


def library(parent, start, limit):
    if parent == "lib-shows" or parent == "":
        rows = [item("show", i, n, y, o, k) for k, (i, n, y, o) in enumerate(SHOWS)] if parent == "lib-shows" else []
    else:
        rows = [item("movie", i, n, y, o, k) for k, (i, n, y, o) in enumerate(MOVIES)]
    return {"Items": rows[start:start + limit], "TotalRecordCount": len(rows), "StartIndex": start}


class Handler(BaseHTTPRequestHandler):
    protocol_version = "HTTP/1.1"

    def log_message(self, fmt, *args):
        pass

    def _log(self, verb, path):
        with open(LOG, "a") as f:
            f.write(f"{time.strftime('%H:%M:%S')} {verb} {path}\n")

    def _send(self, body, ctype="application/json"):
        self.send_response(200)
        self.send_header("Content-Type", ctype)
        self.send_header("Content-Length", str(len(body)))
        self.end_headers()
        self.wfile.write(body)

    def _json(self, payload):
        self._send(json.dumps(payload).encode())

    def do_POST(self):
        length = int(self.headers.get("Content-Length") or 0)
        if length:
            self.rfile.read(length)
        self._log("POST", self.path)
        if "AuthenticateByName" in self.path or "Authenticate" in self.path:
            self._json(
                {
                    "AccessToken": "mock-token",
                    "ServerId": "mock-server",
                    "User": {"Id": "mock-user", "Name": "Mock User", "PrimaryImageTag": "u"},
                }
            )
        else:
            self._json({})

    def do_GET(self):
        path = urllib.parse.urlparse(self.path).path
        query = urllib.parse.parse_qs(urllib.parse.urlparse(self.path).query)
        self._log("GET", self.path)

        if HANG and HANG in self.path:
            # A provider that never answers: the UI must still terminate.
            time.sleep(3600)
            return
        if DELAY:
            time.sleep(DELAY)

        if path.endswith("/Views"):
            return self._json({"Items": SECTIONS, "TotalRecordCount": len(SECTIONS)})
        if "/Items/Resume" in path or "/Items/Latest" in path or "NextUp" in path:
            rows = [item("movie", i, n, y, o, k) for k, (i, n, y, o) in enumerate(MOVIES[:4])]
            if "Resume" in path:
                for k, r in enumerate(rows):
                    r["UserData"]["PlaybackPositionTicks"] = 1_800_000_000
                    r["UserData"]["PlayedPercentage"] = 25 + k * 10
            return self._json({"Items": rows, "TotalRecordCount": len(rows)})
        if "/Images/" in path or path.endswith("/Primary"):
            return self._send(poster(path.split("/Images/", 1)[0]), "image/png")
        if "/Items/" in path and "/Images" not in path:
            ident = path.rsplit("/", 1)[-1]
            for i, n, y, o in MOVIES:
                if i == ident:
                    return self._json(item("movie", i, n, y, o))
            for i, n, y, o in SHOWS:
                if i == ident:
                    return self._json(item("show", i, n, y, o))
            return self._json(item("movie", ident, "Unknown", 2024, ""))
        if "/Items" in path:
            parent = (query.get("parentId") or [""])[0]
            if not parent:
                parent = (query.get("ParentId") or [""])[0]
            try:
                start = max(0, int(query.get("StartIndex", ["0"])[0]))
                limit = max(0, int(query.get("Limit", ["100"])[0]))
            except ValueError:
                return self._json({"Items": [], "TotalRecordCount": 0})
            return self._json(library(parent, start, limit))
        if "System/Info" in path or "Branding" in path or "DisplayPreferences" in path:
            return self._json({"ServerName": "Mock Jellyfin", "Version": "10.9.0", "Id": "mock-server"})
        return self._json({"Items": [], "TotalRecordCount": 0})


if __name__ == "__main__":
    open(LOG, "w").close()
    sys.stderr.write(f"mock jellyfin on :{PORT} (log {LOG}, hang={HANG or '-'})\n")
    ThreadingHTTPServer(("127.0.0.1", PORT), Handler).serve_forever()
