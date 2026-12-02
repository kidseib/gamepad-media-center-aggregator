#!/usr/bin/env bash
# Seeds a desktop config for the UI capture job.
#
# `mock` server: the local mock Jellyfin, with the token it accepts, plus a
# signed-in profile so the capture exercises the normal path.
#
# Optional third argument: a SECOND Jellyfin server whose URL nothing listens on.
# Optional fourth argument: a second REACHABLE Jellyfin server. Either one makes
# two configured sources, so the app takes its unified/aggregated path — which is
# the only configuration in which the aggregate deadline and the partial-render
# rules exist at all. One source never aggregates (AppConfig::backend()).
# Optional fifth: poster badges on/off (default off). Optional sixth: a saved
# combined-Movies source scope ("second-server") for the visible active-source
# label. Optional seventh: the reachable second source's display name, so a
# capture can exercise two servers that share a name. These live in the same
# settings JSON a user's app writes.
#
#   dead-url   -> "one source is down" (refused connection, fast failure)
#   second-url -> "one source is slow/half-broken" (the other still answers)
#
# Usage: seed-config.sh <config-dir> [port] [dead-url] [second-url] [badges] [filter-source] [second-name]
set -eu
DIR="${1:?config dir}"
PORT="${2:-8096}"
DEAD="${3:-}"
SECOND="${4:-}"
BADGES="${5:-off}"
FILTER="${6:-}"
SECOND_NAME="${7:-Second Server}"
case "$BADGES" in
  on|true|1) BADGES=true ;;
  *) BADGES=false ;;
esac
SETTING_EXTRA=""
if [ -n "$FILTER" ]; then
  SETTING_EXTRA=",
    \"library_sort\": { \"agg:all:movie\": \"addedAt,1,0,${FILTER}\" }"
fi
mkdir -p "$DIR"
EXTRA_SERVER=""
if [ -n "$DEAD" ]; then
  EXTRA_SERVER="${EXTRA_SERVER},
    {
      \"id\": \"dead-server\",
      \"name\": \"Dead Server\",
      \"access_token\": \"dead-token\",
      \"urls\": [\"${DEAD}\"],
      \"type\": \"jellyfin\",
      \"addons\": []
    }"
fi
if [ -n "$SECOND" ]; then
  EXTRA_SERVER="${EXTRA_SERVER},
    {
      \"id\": \"second-server\",
      \"name\": \"${SECOND_NAME}\",
      \"access_token\": \"mock-token\",
      \"urls\": [\"${SECOND}\"],
      \"type\": \"jellyfin\",
      \"addons\": []
    }"
fi
if [ -n "$DEAD" ] || [ -n "$SECOND" ]; then
  echo "seeded $DIR/config.json (jellyfin :$PORT, dead='${DEAD}' second='${SECOND}', badges=$BADGES, filter='${FILTER}') -> unified"
else
  echo "seeded $DIR/config.json (jellyfin :$PORT) -> single source"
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
    "app_ui_scale": "720p",
    "library_provider_badges": ${BADGES}${SETTING_EXTRA}
  }
}
JSON
