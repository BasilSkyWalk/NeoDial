#!/usr/bin/env bash
set -euo pipefail

public=https://github.com/BasilSkyWalk/echopod.git
private=$(git remote get-url origin)
work=$(mktemp -d)

git clone --quiet --single-branch --branch engine-line "$private" "$work/engine"
git -C "$work/engine" pull --no-rebase --no-edit "$public" main
git -C "$work/engine" push --quiet origin engine-line
git subtree pull --prefix engine origin engine-line --squash \
    -m "chore: merge echopod main into the private engine"
rm -rf "$work"
