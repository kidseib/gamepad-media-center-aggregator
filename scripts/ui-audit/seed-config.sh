#!/usr/bin/env bash
# Seeds a desktop config for the UI capture job.
#
# `mock` server: the local mock Jellyfin, with the token it accepts, plus a
# signed-in profile so the capture exercises the normal path.
#
# Optional third argument: a SECOND Jellyfin server whose URL nothing listens on.
# With two configured sources the app takes its unified/aggregated path, so the
# capture shows partial results from the reachable server plus the failed one —
# the "one source is down" case the hardware reports keep mentioning.
#
# Usage: seed-config.sh <config-dir> [port] [dead-url]
set -eu
DIR="${1:?config dir}"
PORT="${2:-8096}"
DEAD="${3:-}"
mkdir -p "$DIR"
if [ -n "$DEAD" ]; then
  EXTRA_SERVER=",
    {
      \"id\": \"dead-server\",
      \"name\": \"Dead Server\",
      \"access_token\": \"dead-token\",
      \"urls\": [\"${DEAD}\"],
      \"type\": \"jellyfin\",
      \"addons\": []
    }"
  echo "seeded $DIR/config.json (jellyfin :$PORT + unreachable $DEAD)"
else
  EXTRA_SERVER=""
  echo "seeded $DIR/config.json (jellyfin :$PORT)"
fi
cat > "$DIR/config.json" <<JSON
{
  "user_id": "mock-user",
  "device": "PS4flix capture",
  "users": [
    {
      "id": "mock-user",
      "name": "Household",
      "access_token": "mock-token",
      "server_id": "mock-server",
      "thumb": ""
    }
  ],
  "servers": [
    {
      "id": "mock-server",
      "name": "Mock Jellyfin",
      "access_token": "mock-token",
      "urls": ["http://127.0.0.1:${PORT}"],
      "type": "jellyfin",
      "addons": []
    }${EXTRA_SERVER}
  ],
  "remotes": [],
  "pins": [],
  "setting": {
    "keymap": "xbox",
    "single": false,
    "debug": false,
    "app_theme": "dark",
    "app_ui_scale": "720p"
  }
}
JSON
