#!/bin/bash
# Run by the pacman hook (as root) after kwin is upgraded: rebuilds the effect
# as the user who owns this folder. Never fails the pacman transaction.
DIR="$(cd "$(dirname "$(readlink -f "$0")")" && pwd)"
OWNER="$(stat -c %U "$DIR")"
LOG="$DIR/build/auto-rebuild.log"
mkdir -p "$DIR/build"
{
  echo "== $(date) $(pacman -Q kwin 2>/dev/null)"
  if runuser -u "$OWNER" -- "$DIR/build.sh"; then
    echo "OK - log out and back in to use the new build"
  else
    echo "FAILED - see above"
  fi
} >>"$LOG" 2>&1
chown "$OWNER": "$LOG" "$DIR/build"
tail -1 "$LOG" | sed 's/^/ledborder: /'
exit 0
