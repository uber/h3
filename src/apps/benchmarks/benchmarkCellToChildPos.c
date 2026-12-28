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

// Fixtures: a resolution 9 hexagon and pentagon, and their base cells
#define NUM_HEX_CHILDREN 2401
#define NUM_PENT_CHILDREN 2001
H3Index hex = 0x89283080ddbffff;
H3Index hexBaseCell = 0x8029fffffffffff;
H3Index pent = 0x89080000003ffff;
H3Index pentBaseCell = 0x8009fffffffffff;

BEGIN_BENCHMARKS();

// All resolution 13 children of the resolution 9 cells
H3Index *hexChildren = calloc(NUM_HEX_CHILDREN, sizeof(H3Index));
H3Index *pentChildren = calloc(NUM_PENT_CHILDREN, sizeof(H3Index));
int64_t *hexPositions = calloc(NUM_HEX_CHILDREN, sizeof(int64_t));
int64_t *pentPositions = calloc(NUM_PENT_CHILDREN, sizeof(int64_t));
if (H3_EXPORT(cellToChildren)(hex, 13, hexChildren) ||
    H3_EXPORT(cellToChildren)(pent, 13, pentChildren)) {
    printf("Failed\n");
    return 1;
}
// Their positions among the resolution 13 children of the base cells
for (int j = 0; j < NUM_HEX_CHILDREN; j++) {
    if (H3_EXPORT(cellToChildPos)(hexChildren[j], 0, &hexPositions[j])) {
        printf("Failed\n");
        return 1;
    }
}
for (int j = 0; j < NUM_PENT_CHILDREN; j++) {
    if (H3_EXPORT(cellToChildPos)(pentChildren[j], 0, &pentPositions[j])) {
        printf("Failed\n");
        return 1;
    }
}
int64_t pos;
H3Index cell;
int64_t acc = 0;

BENCHMARK(cellToChildPosHex4, 1000, {
    for (int j = 0; j < NUM_HEX_CHILDREN; j++) {
        H3_EXPORT(cellToChildPos)(hexChildren[j], 9, &pos);
        acc ^= pos;
    }
});
BENCHMARK(cellToChildPosHex13, 1000, {
    for (int j = 0; j < NUM_HEX_CHILDREN; j++) {
        H3_EXPORT(cellToChildPos)(hexChildren[j], 0, &pos);
        acc ^= pos;
    }
});
BENCHMARK(cellToChildPosPent4, 1000, {
    for (int j = 0; j < NUM_PENT_CHILDREN; j++) {
        H3_EXPORT(cellToChildPos)(pentChildren[j], 9, &pos);
        acc ^= pos;
    }
});
BENCHMARK(cellToChildPosPent13, 1000, {
    for (int j = 0; j < NUM_PENT_CHILDREN; j++) {
        H3_EXPORT(cellToChildPos)(pentChildren[j], 0, &pos);
        acc ^= pos;
    }
});

BENCHMARK(childPosToCellHex4, 1000, {
    for (int j = 0; j < NUM_HEX_CHILDREN; j++) {
        H3_EXPORT(childPosToCell)(j, hex, 13, &cell);
        acc ^= (int64_t)cell;
    }
});
BENCHMARK(childPosToCellHex13, 1000, {
    for (int j = 0; j < NUM_HEX_CHILDREN; j++) {
        H3_EXPORT(childPosToCell)(hexPositions[j], hexBaseCell, 13, &cell);
        acc ^= (int64_t)cell;
    }
});
BENCHMARK(childPosToCellPent4, 1000, {
    for (int j = 0; j < NUM_PENT_CHILDREN; j++) {
        H3_EXPORT(childPosToCell)(j, pent, 13, &cell);
        acc ^= (int64_t)cell;
    }
});
BENCHMARK(childPosToCellPent13, 1000, {
    for (int j = 0; j < NUM_PENT_CHILDREN; j++) {
        H3_EXPORT(childPosToCell)(pentPositions[j], pentBaseCell, 13, &cell);
        acc ^= (int64_t)cell;
    }
});

free(hexChildren);
free(pentChildren);
free(hexPositions);
free(pentPositions);
// Use the results so that the calls are not optimized away
if (acc == 1) {
    printf("Unexpected\n");
}

END_BENCHMARKS();
