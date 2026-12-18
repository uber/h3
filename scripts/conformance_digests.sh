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

# Writes the digests group of the conformance suite. mkConformance streams
# the text of each digest stream to stdout and this script pipes it into the
# platform's SHA-256 tool, so the text is never stored. See
# dev-docs/conformance.md. conformance_digests.ps1 is the PowerShell counterpart.
#
#   conformance_digests.sh <path-to-mkConformance> <out-dir> [max-res] [seed]
#
# Writes <out-dir>/digests/resolutions.jsonl, one line per resolution
# 0..max-res (default 6) with one digest per stream over every cell of the
# resolution, <out-dir>/digests/samples.jsonl, one line per resolution 8..15
# and tier with one digest per stream over the first cells of the resolution's
# sample, and <out-dir>/digests/patterns.jsonl, one line per tier of the
# validity stream. To find where an implementation departs from a digest,
# compare the text itself:
#
#   mkConformance --digest-text <stream> <res> [<first-base-cell> <last-base-cell>]
set -euo pipefail

generator=$1
out=$2/digests
maxRes=${3:-6}
seed=${4:-}

streams="cells children compact disks distances edges inspection localIj
parents polygons rings roundTrip vertexes"
polygonsMaxRes=2
patternCounts="100000 1000000 10000000"
sampleMinRes=8
sampleMaxRes=15
sampleCounts="10000 100000 1000000"

if command -v sha256sum >/dev/null; then
    sha256() { sha256sum | cut -d' ' -f1; }
else
    sha256() { shasum -a 256 | cut -d' ' -f1; }
fi

mkdir -p "$out"

for res in $(seq 0 "$maxRes"); do
    count=$("$generator" --digest-text cells "$res" | wc -l | tr -d ' ')
    row="{\"res\":$res,\"count\":$count,\"digests\":{"
    sep=
    for stream in $streams; do
        if [ "$stream" = polygons ] && [ "$res" -gt "$polygonsMaxRes" ]; then
            continue
        fi
        digest=$("$generator" --digest-text "$stream" "$res" | sha256)
        row="$row$sep\"$stream\":\"$digest\""
        sep=,
    done
    echo "$row}}"
done >"$out/resolutions.jsonl"

for res in $(seq "$sampleMinRes" "$sampleMaxRes"); do
    for count in $sampleCounts; do
        row="{\"res\":$res,\"count\":$count,\"digests\":{"
        sep=
        for stream in $streams; do
            if [ "$stream" = polygons ]; then
                continue
            fi
            digest=$("$generator" ${seed:+-s "$seed"} --sample-text "$stream" "$res" "$count" | sha256)
            row="$row$sep\"$stream\":\"$digest\""
            sep=,
        done
        echo "$row}}"
    done
done >"$out/samples.jsonl"

for count in $patternCounts; do
    digest=$("$generator" ${seed:+-s "$seed"} --pattern-text "$count" | sha256)
    echo "{\"count\":$count,\"digests\":{\"validity\":\"$digest\"}}"
done >"$out/patterns.jsonl"
