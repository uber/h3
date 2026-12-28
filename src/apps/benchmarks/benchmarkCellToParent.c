/*
 * Copyright 2026 Uber Technologies, Inc.
 *
 * Licensed under the Apache License, Version 2.0 (the "License");
 * you may not use this file except in compliance with the License.
 * You may obtain a copy of the License at
 *
 *         http://www.apache.org/licenses/LICENSE-2.0
 *
 * Unless required by applicable law or agreed to in writing, software
 * distributed under the License is distributed on an "AS IS" BASIS,
 * WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 * See the License for the specific language governing permissions and
 * limitations under the License.
 */
#include <stdlib.h>

#include "benchmark.h"
#include "h3api.h"

// Fixtures
#define NUM_CELLS 2401
H3Index hex = 0x89283080ddbffff;

BEGIN_BENCHMARKS();

// All resolution 13 children of a resolution 9 cell
H3Index *cells = calloc(NUM_CELLS, sizeof(H3Index));
if (H3_EXPORT(cellToChildren)(hex, 13, cells)) {
    printf("Failed\n");
    return 1;
}
H3Index parent;
H3Index acc = 0;

BENCHMARK(cellToParent1, 1000, {
    for (int j = 0; j < NUM_CELLS; j++) {
        H3_EXPORT(cellToParent)(cells[j], 12, &parent);
        acc ^= parent;
    }
});
BENCHMARK(cellToParent4, 1000, {
    for (int j = 0; j < NUM_CELLS; j++) {
        H3_EXPORT(cellToParent)(cells[j], 9, &parent);
        acc ^= parent;
    }
});
BENCHMARK(cellToParent13, 1000, {
    for (int j = 0; j < NUM_CELLS; j++) {
        H3_EXPORT(cellToParent)(cells[j], 0, &parent);
        acc ^= parent;
    }
});

free(cells);
// Use the result so that the calls are not optimized away
if (acc == 1) {
    printf("Unexpected\n");
}

END_BENCHMARKS();
