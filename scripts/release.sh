#!/usr/bin/env bash
# Interactive release: picks the next version, bumps it in CMakeLists.txt, commits, tags and pushes.
# The pushed tag starts .github/workflows/release.yml, which builds Linux, macOS and Windows downloads.
set -euo pipefail

cd "$(git rev-parse --show-toplevel)"

bold() { printf '\033[1m%s\033[0m\n' "$*"; }
die() { printf '\033[31m%s\033[0m\n' "$*" >&2; exit 1; }

# --- checks -------------------------------------------------------------------------------------
[[ -z "$(git status --porcelain)" ]] || die "You have uncommitted changes. Commit or stash them first."

branch=$(git branch --show-current)
[[ -n "$branch" ]] || die "Not on a branch (detached HEAD)."
remote=$(git config "branch.$branch.remote" || echo origin)

echo "Fetching from $remote…"
git fetch --quiet --tags "$remote"
if git rev-parse --verify --quiet "$remote/$branch" >/dev/null; then
    behind=$(git rev-list --count "HEAD..$remote/$branch")
    [[ "$behind" == 0 ]] || die "$branch is $behind commit(s) behind $remote/$branch. Pull first."
fi

# --- pick a version -----------------------------------------------------------------------------
last=$(git tag --list 'v[0-9]*.[0-9]*.[0-9]*' --sort=-v:refname | head -n1)
if [[ -n "$last" ]]; then
    base=${last#v}
    range="$last..HEAD"
else
    base=$(sed -nE 's/^project\([^)]*VERSION ([0-9]+\.[0-9]+\.[0-9]+).*/\1/p' CMakeLists.txt)
    base=${base:-0.0.0}
    range="HEAD"
fi
IFS=. read -r major minor patch <<<"$base"

echo
bold "Branch:       $branch"
bold "Last release: ${last:-none yet}"
echo
echo "Changes since then:"
git --no-pager log --oneline --no-decorate "$range" | head -n 20 | sed 's/^/  /'
count=$(git rev-list --count "$range")
(( count > 20 )) && echo "  … and $((count - 20)) more"
(( count > 0 )) || die "Nothing new since $last."
echo

if [[ -n "$last" ]]; then
    p="v$major.$minor.$((patch + 1))"; plabel="patch: fixes"
else
    p="v$base"; plabel="first release (the version in CMakeLists.txt)"
fi
m="v$major.$((minor + 1)).0"
M="v$((major + 1)).0.0"
echo "  1) $p   $plabel"
echo "  2) $m   minor: new features"
echo "  3) $M   major: big changes"
echo "  or type a version, e.g. v1.2.3"
read -rp "Version [1]: " choice
case "${choice:-1}" in
    1) version=$p ;;
    2) version=$m ;;
    3) version=$M ;;
    *) version=$choice ;;
esac
[[ "$version" == v* ]] || version="v$version"
[[ "$version" =~ ^v[0-9]+\.[0-9]+\.[0-9]+$ ]] || die "\"$version\" isn't a version like v1.2.3."
git rev-parse --verify --quiet "refs/tags/$version" >/dev/null && die "Tag $version already exists."

# --- confirm ------------------------------------------------------------------------------------
number=${version#v}
current=$(sed -nE 's/^project\([^)]*VERSION ([0-9]+\.[0-9]+\.[0-9]+).*/\1/p' CMakeLists.txt)
echo
bold "About to release $version:"
[[ "$current" != "$number" ]] && echo "  • set the version in CMakeLists.txt ($current → $number) and commit it"
echo "  • tag $version"
echo "  • push $branch and $version to $remote, which starts the release build"
read -rp "Go ahead? [y/N] " ok
[[ "$ok" =~ ^[Yy]$ ]] || die "Cancelled. Nothing was changed."

# --- do it --------------------------------------------------------------------------------------
if [[ "$current" != "$number" ]]; then
    sed -i.bak -E "s/^(project\([^)]*VERSION )[0-9]+\.[0-9]+\.[0-9]+/\1$number/" CMakeLists.txt
    rm -f CMakeLists.txt.bak
    git add CMakeLists.txt
    git commit --quiet -m "Release $version"
fi
git tag -a "$version" -m "Improv Toolkit $version"
git push --quiet "$remote" "$branch"
git push --quiet "$remote" "$version"

echo
bold "Released $version."
url=$(git remote get-url "$remote" | sed -E 's#^git@github.com:#https://github.com/#; s#\.git$##')
if [[ "$url" == https://github.com/* ]]; then
    echo "Build progress: $url/actions"
    echo "Release page:   $url/releases/tag/$version (appears when the builds finish, ~10–20 min)"
fi
