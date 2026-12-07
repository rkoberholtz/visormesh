#!/bin/sh
# Prints the CHANGELOG.md entry for a version: the lines under "## [<version>]"
# up to the next "## " heading. Fails if there's no entry or it's empty. The
# release workflows run it to check a tag and to get the release notes.
#
#   sh palm-client/tools/changelog_entry.sh 0.2 [CHANGELOG.md]
set -eu

ver="$1"
file="${2:-CHANGELOG.md}"

entry=$(awk -v h="## [$ver]" '
	index($0, h) == 1 { found = 1; next }
	found && /^## / { exit }
	found
' "$file" | sed -e '/./,$!d')

if [ -z "$(printf '%s' "$entry" | tr -d ' \t\n')" ]; then
	echo "$file has no entry for $ver: add a \"## [$ver] - <date>\" section" >&2
	exit 1
fi
printf '%s\n' "$entry"
