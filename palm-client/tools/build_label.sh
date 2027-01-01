#!/bin/sh
# Writes build/build_label.h: what About adds to the version when this isn't
# a release, " dev " and the last commit that changed palm-client, with a "+"
# if there are changes since. A release (HEAD, or GitHub's tag, is v<VERSION>)
# adds nothing. Run by the Makefile, from palm-client; only touches the file
# when it changes, so builds aren't repeated.
out=build/build_label.h
version=$(sed -n 's/^VERSION ID 1 "\([0-9.]*\)".*/\1/p' resources/visormesh.rcp)

if [ -n "$GITHUB_SHA" ]; then
	# the CI container has no git
	label=" dev $(printf %.7s "$GITHUB_SHA")"
	[ "$GITHUB_REF_NAME" = "v$version" ] && label=
elif commit=$(git log -1 --format=%h --abbrev=7 -- . 2>/dev/null) && [ -n "$commit" ]; then
	label=" dev $commit"
	if [ -n "$(git status --porcelain --untracked-files=no -- . 2>/dev/null)" ]; then
		label="$label+"
	elif git tag --points-at HEAD 2>/dev/null | grep -qxF "v$version"; then
		label=
	fi
elif [ -f "$out" ]; then
	exit 0          # in Docker, which has no repo: what the host wrote
else
	label=          # a downloaded copy of the source
fi

line="#define VM_BUILD_LABEL \"$label\""
[ -f "$out" ] && [ "$(cat "$out")" = "$line" ] && exit 0
mkdir -p build && printf '%s\n' "$line" > "$out"
