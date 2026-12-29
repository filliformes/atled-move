#!/bin/bash
# Upload to a side folder, then rename into place: copying straight over a dsp.so
# that Schwung has loaded can crash the Move. The new version is heard once the
# module is loaded again (or after a power cycle).
set -e
MODULE_ID="atled-move"
MOVE_HOST="${MOVE_HOST:-move.local}"
DEST="/data/UserData/schwung/modules/sound_generators/$MODULE_ID"
NEW="/data/UserData/$MODULE_ID.new"
cd "$(dirname "$0")/.."

echo "Installing $MODULE_ID to $MOVE_HOST..."
ssh "root@$MOVE_HOST" "rm -rf $NEW && mkdir -p $NEW $DEST"
scp dist/$MODULE_ID/* "root@$MOVE_HOST:$NEW/"
ssh "root@$MOVE_HOST" "chmod 755 $NEW/dsp.so && chmod 644 $NEW/*.json && chown -R ableton:users $NEW $DEST && for f in $NEW/*; do mv -f \$f $DEST/; done && rmdir $NEW && ls -la $DEST"
echo "Done. Reload the module (or power-cycle the Move)."
