#!/bin/sh
# Tests tools/changelog_entry.sh, which the release workflows use to refuse a
# tag with no CHANGELOG.md entry. Run from palm-client/ (make test).
set -u

script=tools/changelog_entry.sh
dir=$(mktemp -d)
trap 'rm -rf "$dir"' EXIT
fails=0

check() {	# name, expected exit status, expected output, version
	out=$(sh "$script" "$4" "$dir/CHANGELOG.md" 2>/dev/null)
	st=$?
	if [ "$st" != "$2" ] || [ "$out" != "$3" ]; then
		echo "FAIL $1: status $st, output [$out]"
		fails=$((fails + 1))
	fi
}

cat > "$dir/CHANGELOG.md" <<'EOF'
# Changelog

## [Unreleased]

## [0.10] - 2027-01-02

### Fixed

- Ten.

## [0.2] - 2026-12-10

## [0.1] - 2026-11-11

First release.

### Added

- One.

EOF

check "entry in the middle" 0 "### Fixed

- Ten." 0.10
check "last entry, trailing blanks trimmed" 0 "First release.

### Added

- One." 0.1
check "empty entry" 1 "" 0.2
check "empty Unreleased" 1 "" Unreleased
check "missing version" 1 "" 0.3
check "prefix of another version" 1 "" 0.
rm "$dir/CHANGELOG.md"
check "no changelog" 1 "" 0.1

[ "$fails" = 0 ] && echo "changelog: all tests passed"
exit "$fails"
