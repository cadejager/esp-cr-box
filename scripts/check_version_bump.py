#!/usr/bin/env python3
"""Fail if firmware files changed but the version was not bumped past the latest tag."""
import fnmatch
import re
import subprocess
import sys


def read_version(core_yaml_text):
    m = re.search(r'^substitutions:.*?^[ \t]+version:[ \t]*"?([^"\s#]+)"?',
                  core_yaml_text, re.S | re.M)
    if not m:
        raise ValueError("no version substitution found")
    return m.group(1)


def parse(v):
    m = re.fullmatch(r"v?(\d+)\.(\d+)\.(\d+)", v.strip())
    if not m:
        raise ValueError(f"not a version: {v!r}")
    return tuple(int(x) for x in m.groups())


def is_firmware_path(path):
    if path.startswith(("packages/", "components/")):
        return True
    return "/" not in path and fnmatch.fnmatch(path, "*.yaml")


def check(changed, version, latest_tag):
    if latest_tag is None or not any(is_firmware_path(p) for p in changed):
        return None
    if parse(version) <= parse(latest_tag):
        return (f"Firmware files changed but version {version} is not greater "
                f"than latest tag {latest_tag}; bump 'version' in cr-box-core.yaml.")
    return None


def _git(*args):
    return subprocess.run(["git", *args], check=True, capture_output=True,
                          text=True).stdout


def main(argv):
    if len(argv) != 2:
        print("usage: check_version_bump.py <base-ref>", file=sys.stderr)
        return 2
    changed = _git("diff", "--name-only", f"{argv[1]}...HEAD").split()
    tags = _git("tag", "-l", "v*", "--sort=-v:refname").split()
    with open("cr-box-core.yaml") as f:
        version = read_version(f.read())
    err = check(changed, version, tags[0] if tags else None)
    if err:
        print(err, file=sys.stderr)
        return 1
    print(f"version check OK ({version})")
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
