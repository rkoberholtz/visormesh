#!/bin/sh
# tools/build_label.sh: a release's About has no label, any other build's does.
tool=$(pwd)/tools/build_label.sh
dir=$(mktemp -d) || exit 1
trap 'rm -rf "$dir"' EXIT
fail=0
check() {       # expected label, what it's about
	sh "$tool"
	[ "$(cat build/build_label.h)" = "#define VM_BUILD_LABEL \"$1\"" ] || { echo "FAIL $2: $(cat build/build_label.h)"; fail=1; }
}
unset GITHUB_SHA GITHUB_REF_NAME
GIT_CEILING_DIRECTORIES=$dir; export GIT_CEILING_DIRECTORIES
mkdir -p "$dir/repo/app/resources" && cd "$dir/repo/app" || exit 1
echo 'VERSION ID 1 "1.2.3"' > resources/visormesh.rcp

check "" "source without a repo"
echo '#define VM_BUILD_LABEL " dev abc"' > build/build_label.h
check " dev abc" "in Docker, the host's is kept"
GITHUB_SHA=0123456789abcdef; export GITHUB_SHA
GITHUB_REF_NAME=dev; export GITHUB_REF_NAME
check " dev 0123456" "CI, a branch"
GITHUB_REF_NAME=v1.2.3
check "" "CI, the release's tag"
GITHUB_REF_NAME=v1.2.4
check " dev 0123456" "CI, another tag"
unset GITHUB_SHA GITHUB_REF_NAME

if command -v git >/dev/null; then
	g() { git -c user.name=t -c user.email=t@example.com -c commit.gpgsign=false -c tag.gpgsign=false "$@" >/dev/null 2>&1; }
	echo build/ > .gitignore
	g init .. ; g add -A; g commit -m one
	h=$(git log -1 --format=%h --abbrev=7)
	check " dev $h" "a commit"
	g tag v1.2.2; check " dev $h" "another version's tag"
	g tag -a v1.2.3 -m r; check "" "the release's tag"
	echo >> resources/visormesh.rcp; check " dev $h+" "changed since the release"
	g checkout .; echo x > ../other; g add -A ..; g commit -m two
	check " dev $h" "a later commit outside the app"
	touch -t 202001010000 build/build_label.h; sh "$tool"
	[ -n "$(find build/build_label.h -mtime +1)" ] || { echo "FAIL rewritten without a change"; fail=1; }
else
	echo "build_label: no git here, its cases weren't run"
fi
[ $fail = 0 ] && echo "build_label: all tests passed"
exit $fail
