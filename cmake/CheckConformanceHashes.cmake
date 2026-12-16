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

# Checks that every record file the conformance suite manifest lists has the
# SHA-256 the manifest gives for it (dev-docs/conformance.md).
#
# usage: cmake -DMANIFEST=<manifest.json> -P CheckConformanceHashes.cmake

if(NOT MANIFEST)
    message(FATAL_ERROR "usage: cmake -DMANIFEST=<manifest.json> -P ...")
endif()

file(READ "${MANIFEST}" manifest)
get_filename_component(dir "${MANIFEST}" DIRECTORY)

string(JSON count LENGTH "${manifest}" files)
if(count EQUAL 0)
    message(FATAL_ERROR "${MANIFEST}: manifest lists no record files")
endif()

set(failed FALSE)
math(EXPR last "${count} - 1")
foreach(i RANGE ${last})
    string(JSON name MEMBER "${manifest}" files ${i})
    string(JSON expected GET "${manifest}" files "${name}" sha256)
    file(SHA256 "${dir}/${name}" actual)
    if(NOT actual STREQUAL expected)
        message(
            SEND_ERROR
                "${name}: sha256 ${actual}, manifest says ${expected}; "
                "regenerate the manifest (dev-docs/conformance.md)")
        set(failed TRUE)
    endif()
endforeach()

if(NOT failed)
    message(STATUS "${MANIFEST}: ${count} record files match")
endif()
