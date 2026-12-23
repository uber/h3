#!/usr/bin/env bash
# Copyright 2026 Uber Technologies, Inc.
#
# Licensed under the Apache License, Version 2.0 (the "License");
# you may not use this file except in compliance with the License.
# You may obtain a copy of the License at
#
#     http://www.apache.org/licenses/LICENSE-2.0
#
# Unless required by applicable law or agreed to in writing, software
# distributed under the License is distributed on an "AS IS" BASIS,
# WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
# See the License for the specific language governing permissions and
# limitations under the License.

# Regenerates the conformance suite with the mkConformance binary given as
# the first argument and compares the discrete record files against the
# committed ones under tests/inputfiles. Files under floats/ are judged by
# the runners under tolerance and are not byte-compared: a compiler or libm
# change may legitimately move their last digit. Files under regions/ are
# compared with their polygon coordinates removed for the same reason, so
# only the fills are byte-compared. See dev-docs/conformance.md.
#
#   conformance_check.sh <path-to-mkConformance> [group-or-file]...
#
# Without groups, every group present in tests/inputfiles except digests is
# regenerated; digests is written by conformance_digests.sh instead.
set -eu

generator=$1
shift
root=$(cd "$(dirname "$0")/.." && pwd)
committed="$root/tests/inputfiles"
out=$(mktemp -d)
trap 'rm -rf "$out"' EXIT

if [ $# -eq 0 ]; then
    for dir in "$committed"/*/; do
        group=$(basename "$dir")
        if [ "$group" != digests ]; then
            set -- "$@" "$group"
        fi
    done
fi

args=()
for group in "$@"; do
    mkdir -p "$out/${group%%/*}"
    args+=(-g "$group")
done

"$generator" -o "$out" "${args[@]}"

# Prints a regions file without its polygon and multiPolygon values.
discrete() {
    python3 -c '
import json, sys
for line in open(sys.argv[1]):
    record = json.loads(line)
    record.pop("polygon", None)
    record.pop("multiPolygon", None)
    print(json.dumps(record, sort_keys=True))
' "$1"
}

status=0
for file in $(cd "$out" && find . -name '*.jsonl' | sort); do
    file=${file#./}
    case "$file" in
        floats/*) continue ;;
        regions/*)
            discrete "$out/$file" > "$out/regenerated.discrete"
            discrete "$committed/$file" > "$out/committed.discrete"
            if ! cmp -s "$out/regenerated.discrete" "$out/committed.discrete"; then
                echo "conformance_check: $file differs from the committed file" >&2
                status=1
            fi
            continue
            ;;
    esac
    if ! cmp -s "$out/$file" "$committed/$file"; then
        echo "conformance_check: $file differs from the committed file" >&2
        status=1
    fi
done

# A committed file the generator no longer writes is a difference too.
for group in "$@"; do
    for path in "$committed/$group"/*.jsonl "$committed/$group"; do
        [ -f "$path" ] || continue
        file=${path#"$committed/"}
        case "$file" in
            floats/*) continue ;;
        esac
        if [ ! -f "$out/$file" ]; then
            echo "conformance_check: $file is committed but was not regenerated" >&2
            status=1
        fi
    done
done

if [ "$status" -eq 0 ]; then
    echo "conformance_check: regenerated files match tests/inputfiles"
fi
exit "$status"
