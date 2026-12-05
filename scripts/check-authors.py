"""Refuses commits that do not carry the maintainer's identity.

Only the maintainer contributes, so every commit, merges included, is theirs;
a Dependabot commit that GitHub made is the one exception. The messages follow
the shared lmipsum commit rules, which .pre-commit-config.yaml pins.
  python3 scripts/check-authors.py <git revision range>
"""

import subprocess
import sys

MAINTAINER = "26457258+lmipsum@users.noreply.github.com"
DEPENDABOT = "49699333+dependabot[bot]@users.noreply.github.com"
GITHUB = "noreply@github.com"


def git(*arguments):
    """The output of a git command."""
    return subprocess.run(["git", *arguments], check=True, capture_output=True,
                          text=True).stdout


def author_problem(commit):
    """Why a commit's author is refused, or None."""
    author, committer = git("show", "-s", "--format=%ae%n%ce", commit).split("\n")[:2]
    if author == MAINTAINER or (author == DEPENDABOT and committer == GITHUB):
        return None
    return f"author is {author}"


def main(revisions):
    try:
        problems = {commit[:7]: author_problem(commit) for commit in git("rev-list", *revisions).split()}
    except subprocess.CalledProcessError as error:
        print(error.stderr.strip())
        return 1
    for name, problem in problems.items():
        if problem:
            print(f"{name}: {problem}")
    return 1 if any(problems.values()) else 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
