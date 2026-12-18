# Copyright 2026 Uber Technologies, Inc.
#
# Licensed under the Apache License, Version 2.0 (the "License"); you may not
# use this file except in compliance with the License. You may obtain a copy of
# the License at
#
# http://www.apache.org/licenses/LICENSE-2.0
#
# Unless required by applicable law or agreed to in writing, software
# distributed under the License is distributed on an "AS IS" BASIS, WITHOUT
# WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied. See the
# License for the specific language governing permissions and limitations under
# the License.

# Checks the conformance suite's digests files against the library: streams
# the text of each digest stream from mkConformance into a scratch file and
# compares its SHA-256 with the committed digest (dev-docs/conformance.md).
# Resolutions above H3_CONFORMANCE_DIGESTS_MAXRES (default 3), sample tiers
# above H3_CONFORMANCE_SAMPLES_MAXCOUNT (default 10000) and pattern tiers
# above H3_CONFORMANCE_PATTERNS_MAXCOUNT (default 1000000) are skipped.
#
# usage: cmake -DGENERATOR=<mkConformance> -DDIGESTS=<digests-dir>
#              -DSCRATCH=<file> -P CheckConformanceDigests.cmake

if(NOT GENERATOR
   OR NOT DIGESTS
   OR NOT SCRATCH)
    message(
        FATAL_ERROR
            "usage: cmake -DGENERATOR=<mkConformance> -DDIGESTS=<digests-dir> "
            "-DSCRATCH=<file> -P ...")
endif()

set(maxRes 3)
if(DEFINED ENV{H3_CONFORMANCE_DIGESTS_MAXRES})
    set(maxRes $ENV{H3_CONFORMANCE_DIGESTS_MAXRES})
endif()
set(maxSamples 10000)
if(DEFINED ENV{H3_CONFORMANCE_SAMPLES_MAXCOUNT})
    set(maxSamples $ENV{H3_CONFORMANCE_SAMPLES_MAXCOUNT})
endif()
set(maxCount 1000000)
if(DEFINED ENV{H3_CONFORMANCE_PATTERNS_MAXCOUNT})
    set(maxCount $ENV{H3_CONFORMANCE_PATTERNS_MAXCOUNT})
endif()

set(failed FALSE)
set(checked 0)

# digestOf sets out to the SHA-256 of what the generator writes for args.
function(digestOf out)
    execute_process(
        COMMAND "${GENERATOR}" ${ARGN}
        OUTPUT_FILE "${SCRATCH}"
        RESULT_VARIABLE result)
    if(NOT result EQUAL 0)
        message(FATAL_ERROR "mkConformance ${ARGN}: exit status ${result}")
    endif()
    file(SHA256 "${SCRATCH}" digest)
    set(${out}
        ${digest}
        PARENT_SCOPE)
endfunction()

file(STRINGS "${DIGESTS}/resolutions.jsonl" rows)
foreach(row ${rows})
    string(JSON res GET "${row}" res)
    if(res GREATER maxRes)
        continue()
    endif()
    string(JSON count LENGTH "${row}" digests)
    math(EXPR last "${count} - 1")
    foreach(i RANGE ${last})
        string(JSON stream MEMBER "${row}" digests ${i})
        string(JSON expected GET "${row}" digests ${stream})
        digestOf(actual --digest-text ${stream} ${res})
        if(NOT actual STREQUAL expected)
            message(SEND_ERROR "resolutions.jsonl: res ${res} ${stream}: "
                               "sha256 ${actual}, want ${expected}")
            set(failed TRUE)
        endif()
        math(EXPR checked "${checked} + 1")
    endforeach()
endforeach()

file(STRINGS "${DIGESTS}/samples.jsonl" rows)
foreach(row ${rows})
    string(JSON res GET "${row}" res)
    string(JSON samples GET "${row}" count)
    if(samples GREATER maxSamples)
        continue()
    endif()
    string(JSON count LENGTH "${row}" digests)
    math(EXPR last "${count} - 1")
    foreach(i RANGE ${last})
        string(JSON stream MEMBER "${row}" digests ${i})
        string(JSON expected GET "${row}" digests ${stream})
        digestOf(actual --sample-text ${stream} ${res} ${samples})
        if(NOT actual STREQUAL expected)
            message(SEND_ERROR "samples.jsonl: res ${res} count ${samples} "
                               "${stream}: sha256 ${actual}, want ${expected}")
            set(failed TRUE)
        endif()
        math(EXPR checked "${checked} + 1")
    endforeach()
endforeach()

file(STRINGS "${DIGESTS}/patterns.jsonl" rows)
foreach(row ${rows})
    string(JSON count GET "${row}" count)
    if(count GREATER maxCount)
        continue()
    endif()
    string(JSON expected GET "${row}" digests validity)
    digestOf(actual --pattern-text ${count})
    if(NOT actual STREQUAL expected)
        message(SEND_ERROR "patterns.jsonl: count ${count}: "
                           "sha256 ${actual}, want ${expected}")
        set(failed TRUE)
    endif()
    math(EXPR checked "${checked} + 1")
endforeach()

file(REMOVE "${SCRATCH}")
if(checked EQUAL 0)
    message(FATAL_ERROR "${DIGESTS}: no digests checked")
endif()
if(NOT failed)
    message(STATUS "${checked} digests match")
endif()
