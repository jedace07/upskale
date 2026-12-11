#!/bin/sh
# Unpacks the release tarball in /app/extra to the fixed path the finish-args name.
# System installations run this as root with no capabilities, so ownership is not kept
set -eu

fail() {
    echo "$1" >&2
    exit 1
}

rm -rf stage upskale
mkdir stage
bsdtar --no-same-owner -xf upskale.tar.gz -C stage

top="$(find stage -mindepth 1 -maxdepth 1)"
[ "$(printf '%s\n' "$top" | wc -l)" -eq 1 ] && [ -d "$top" ] \
    || fail 'Expected one top-level directory in the Upskale tarball'
[ -f "$top/lib/python3.13/site-packages/upskale/__main__.py" ] \
    || fail 'The Upskale tarball does not hold the app for Python 3.13'
[ -d "$top/share/upskale/models" ] || fail 'The Upskale tarball does not hold the model'

mv "$top" upskale
rm -rf stage upskale.tar.gz
