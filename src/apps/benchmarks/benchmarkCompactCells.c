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
H3Index origin = 0x89283080ddbffff;

BEGIN_BENCHMARKS();

// 30,301 cells, most of which can be compacted
const int k = 100;
int64_t numDisk;
if (H3_EXPORT(maxGridDiskSize)(k, &numDisk)) {
    printf("Failed\n");
    return 1;
}
H3Index *disk = calloc(numDisk, sizeof(H3Index));
if (H3_EXPORT(gridDisk)(origin, k, disk)) {
    printf("Failed\n");
    return 1;
}

// Cells far apart from each other, of which none can be compacted
H3Index *sparse = calloc(numDisk, sizeof(H3Index));
for (int64_t i = 0; i < numDisk; i++) {
    if (H3_EXPORT(cellToCenterChild)(disk[i], 12, &sparse[i])) {
        printf("Failed\n");
        return 1;
    }
}

H3Index *out = calloc(numDisk, sizeof(H3Index));

BENCHMARK(compactCellsDisk7, 10000, { H3_EXPORT(compactCells)(disk, out, 7); });
BENCHMARK(compactCellsDisk331, 10000,
          { H3_EXPORT(compactCells)(disk, out, 331); });
BENCHMARK(compactCellsDisk30301, 100,
          { H3_EXPORT(compactCells)(disk, out, numDisk); });
BENCHMARK(compactCellsSparse4095, 100,
          { H3_EXPORT(compactCells)(sparse, out, 4095); });
BENCHMARK(compactCellsSparse4096, 10,
          { H3_EXPORT(compactCells)(sparse, out, 4096); });

free(disk);
free(sparse);
free(out);

END_BENCHMARKS();
