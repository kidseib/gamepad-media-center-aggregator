#!/usr/bin/env bash
# Seeds a desktop config with ONE mock Jellyfin server.
#
# The capture job needs Home/Movies/Shows to have real rows. Login is untouched:
# this only writes the same config.json the app writes after a normal sign-in,
# with the token the mock server accepts, into the desktop config directory.
#
# Usage: seed-config.sh <config-dir> [port]
set -eu
DIR="${1:?config dir}"
PORT="${2:-8096}"
mkdir -p "$DIR"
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
    }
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
echo "seeded $DIR/config.json (jellyfin :$PORT)"
