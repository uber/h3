/*
 * Copyright 2017-2021 Uber Technologies, Inc.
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
#include <string.h>

#include "constants.h"
#include "h3Index.h"
#include "test.h"

H3Index sunnyvale = 0x89283470c27ffff;

H3Index uncompactable[] = {0x89283470803ffff, 0x8928347081bffff,
                           0x8928347080bffff};
H3Index uncompactableWithZero[] = {0x89283470803ffff, 0x8928347081bffff, 0,
                                   0x8928347080bffff};

static int compareCells(const void *a, const void *b) {
    const H3Index x = *(const H3Index *)a;
    const H3Index y = *(const H3Index *)b;
    return (x > y) - (x < y);
}

/** Shuffles cells the same way each time. */
static void shuffleCells(H3Index *cells, int64_t numCells) {
    uint64_t state = 1;
    for (int64_t i = numCells - 1; i > 0; i--) {
        state = state * UINT64_C(6364136223846793005) + 1442695040888963407;
        const int64_t j = (int64_t)((state >> 33) % (uint64_t)(i + 1));
        const H3Index cell = cells[i];
        cells[i] = cells[j];
        cells[j] = cell;
    }
}

/**
 * Asserts that the children at `res` of some cells compact to these cells, in
 * the order of `uncompactCells` and shuffled.
 */
static void assertCompactsBack(H3Index *cells, int64_t numCells, int res) {
    int64_t numChildren;
    t_assertSuccess(
        H3_EXPORT(uncompactCellsSize)(cells, numCells, res, &numChildren));
    H3Index *children = calloc(numChildren, sizeof(H3Index));
    t_assertSuccess(
        H3_EXPORT(uncompactCells)(cells, numCells, children, numChildren, res));
    qsort(cells, numCells, sizeof(H3Index), compareCells);
    for (int shuffled = 0; shuffled < 2; shuffled++) {
        if (shuffled) shuffleCells(children, numChildren);
        H3Index *out = calloc(numChildren, sizeof(H3Index));
        t_assertSuccess(H3_EXPORT(compactCells)(children, out, numChildren));
        for (int64_t i = numCells; i < numChildren; i++) {
            t_assert(out[i] == H3_NULL, "no more cells than expected");
        }
        qsort(out, numCells, sizeof(H3Index), compareCells);
        t_assert(memcmp(out, cells, numCells * sizeof(H3Index)) == 0,
                 "got the expected cells");
        free(out);
    }
    free(children);
}

/** Asserts that cells of which none can be compacted are returned in order. */
static void assertUnchanged(const H3Index *cells, int64_t numCells) {
    H3Index *out = calloc(numCells, sizeof(H3Index));
    t_assertSuccess(H3_EXPORT(compactCells)(cells, out, numCells));
    int64_t numOut = 0;
    for (int64_t i = 0; i < numCells; i++) {
        if (cells[i] != H3_NULL) {
            t_assert(out[numOut] == cells[i], "cell is returned in order");
            numOut++;
        }
    }
    for (int64_t i = numOut; i < numCells; i++) {
        t_assert(out[i] == H3_NULL, "no other cells are returned");
    }
    free(out);
}

/** The center children at `res` of the cells within `k` of a cell. */
static H3Index *centerChildrenOfDisk(H3Index origin, int k, int res,
                                     int64_t *numCells) {
    t_assertSuccess(H3_EXPORT(maxGridDiskSize)(k, numCells));
    H3Index *cells = calloc(*numCells, sizeof(H3Index));
    t_assertSuccess(H3_EXPORT(gridDisk)(origin, k, cells));
    for (int64_t i = 0; i < *numCells; i++) {
        t_assertSuccess(H3_EXPORT(cellToCenterChild)(cells[i], res, &cells[i]));
    }
    return cells;
}

SUITE(compactCells) {
    TEST(roundtrip) {
        int k = 9;
        int64_t hexCount;
        t_assertSuccess(H3_EXPORT(maxGridDiskSize)(k, &hexCount));
        int expectedCompactCount = 73;

        // Generate a set of hexagons to compact
        H3Index *sunnyvaleExpanded = calloc(hexCount, sizeof(H3Index));
        t_assertSuccess(H3_EXPORT(gridDisk)(sunnyvale, k, sunnyvaleExpanded));

        H3Index *compressed = calloc(hexCount, sizeof(H3Index));
        t_assertSuccess(
            H3_EXPORT(compactCells)(sunnyvaleExpanded, compressed, hexCount));

        int count = 0;
        for (int64_t i = 0; i < hexCount; i++) {
            if (compressed[i] != 0) {
                count++;
            }
        }
        t_assert(count == expectedCompactCount, "got expected compacted count");

        int64_t countUncompact;
        t_assertSuccess(H3_EXPORT(uncompactCellsSize)(compressed, count, 9,
                                                      &countUncompact));
        H3Index *decompressed = calloc(countUncompact, sizeof(H3Index));
        t_assertSuccess(H3_EXPORT(uncompactCells)(compressed, count,
                                                  decompressed, hexCount, 9));

        int count2 = 0;
        for (int i = 0; i < hexCount; i++) {
            if (decompressed[i] != 0) {
                count2++;
            }
        }
        t_assert(count2 == hexCount, "got expected uncompacted count");

        free(compressed);
        free(decompressed);
        free(sunnyvaleExpanded);
    }

    TEST(res0children) {
        H3Index parent;
        setH3Index(&parent, 0, 0, 0);

        int64_t arrSize;
        t_assertSuccess(H3_EXPORT(cellToChildrenSize)(parent, 1, &arrSize));

        H3Index *children = calloc(arrSize, sizeof(H3Index));
        t_assertSuccess(H3_EXPORT(cellToChildren)(parent, 1, children));

        H3Index *compressed = calloc(arrSize, sizeof(H3Index));
        t_assertSuccess(H3_EXPORT(compactCells(children, compressed, arrSize)));
        t_assert(compressed[0] == parent, "got expected parent");
        for (int idx = 1; idx < arrSize; idx++) {
            t_assert(compressed[idx] == 0, "expected only 1 cell");
        }

        free(compressed);
        free(children);
    }

    TEST(res0childrenExceptOne) {
        H3Index parent;
        setH3Index(&parent, 0, 0, 0);

        int64_t arrSize;
        t_assertSuccess(H3_EXPORT(cellToChildrenSize)(parent, 1, &arrSize));

        H3Index *children = calloc(arrSize, sizeof(H3Index));
        t_assertSuccess(H3_EXPORT(cellToChildren)(parent, 1, children));
        H3Index removed = 0x81007ffffffffff;
        for (int idx = 0; idx < arrSize; idx++) {
            if (children[idx] == removed) {
                children[idx] = 0;
                break;
            }
        }

        H3Index *compressed = calloc(arrSize, sizeof(H3Index));
        t_assertSuccess(H3_EXPORT(compactCells(children, compressed, arrSize)));
        int presentCount = 0;
        H3Index expected[] = {
            0x81003ffffffffff, 0 /* removed: 0x81007ffffffffff*/,
            0x8100bffffffffff, 0x8100fffffffffff,
            0x81013ffffffffff, 0x81017ffffffffff,
            0x8101bffffffffff};
        for (int idx = 0; idx < arrSize; idx++) {
            if (compressed[idx]) {
                bool found = false;
                for (int idx2 = 0; !found && idx2 < arrSize; idx2++) {
                    if (expected[idx2] == compressed[idx]) {
                        expected[idx2] =
                            0;  // Don't allow this cell more than once
                        found = true;
                    }
                }
                t_assert(found, "should be in expected set exactly once");
                t_assert(compressed[idx] != parent, "should not get parent");
                t_assert(compressed[idx] != removed,
                         "should not get removed cell");
                presentCount++;
            }
        }
        t_assert(presentCount == 6, "expected number of cells returned");
        free(compressed);
        free(children);
    }

    TEST(allRes1) {
        const int64_t numRes0 = 122;
        const int64_t numRes1 = 842;
        H3Index *cells0 = calloc(numRes0, sizeof(H3Index));
        H3Index *cells1 = calloc(numRes1, sizeof(H3Index));
        H3Index *out = calloc(numRes1, sizeof(H3Index));

        H3_EXPORT(getRes0Cells)(cells0);
        t_assert(cells0[0] == 0x8001fffffffffff,
                 "got expected first res0 cell");

        t_assertSuccess(
            H3_EXPORT(uncompactCells)(cells0, numRes0, cells1, numRes1, 1));

        int64_t numUncompacted = numRes1;
        t_assertSuccess(H3_EXPORT(compactCells)(cells1, out, numUncompacted));

        // Assert that the output of this function matches exactly the set of
        // res 0 cells
        size_t foundCount = 0;
        for (size_t res1Idx = 0; res1Idx < numRes1; res1Idx++) {
            H3Index compactedCell = out[res1Idx];

            if (compactedCell) {
                for (size_t res1DupIdx = 0; res1DupIdx < res1Idx;
                     res1DupIdx++) {
                    t_assert(out[res1DupIdx] != compactedCell,
                             "Duplicated output found");
                }

                bool found = false;
                for (size_t res0Idx = 0; res0Idx < numRes0; res0Idx++) {
                    if (cells0[res0Idx] == compactedCell) {
                        found = true;
                        break;
                    }
                }
                t_assert(found, "Res 0 cell is found");
                foundCount++;
            }
        }
        t_assert(foundCount == numRes0, "all res 0 cells found");

        free(cells0);
        free(cells1);
        free(out);
    }

    TEST(allRes1_variousRanges) {
        const int64_t numRes0 = 122;
        const int64_t numRes1 = 842;
        H3Index *cells0 = calloc(numRes0, sizeof(H3Index));
        H3Index *cells1 = calloc(numRes1, sizeof(H3Index));
        H3Index *out = calloc(numRes1, sizeof(H3Index));

        H3_EXPORT(getRes0Cells)(cells0);
        t_assert(cells0[0] == 0x8001fffffffffff,
                 "got expected first res0 cell");

        t_assertSuccess(
            H3_EXPORT(uncompactCells)(cells0, numRes0, cells1, numRes1, 1));

        // Test various (but not all possible combinations) ranges of res 1
        // cells
        for (int64_t offset = 0; offset < numRes1; offset++) {
            for (int64_t numUncompacted = numRes1 - offset; numUncompacted >= 0;
                 numUncompacted--) {
                memset(out, 0, sizeof(H3Index) * numRes1);

                t_assertSuccess(H3_EXPORT(compactCells)(&cells1[offset], out,
                                                        numUncompacted));
            }
        }

        free(cells0);
        free(cells1);
        free(out);
    }

    TEST(res0) {
        int hexCount = NUM_BASE_CELLS;

        H3Index *res0Hexes = calloc(hexCount, sizeof(H3Index));
        for (int i = 0; i < hexCount; i++) {
            setH3Index(&res0Hexes[i], 0, i, 0);
        }
        H3Index *compressed = calloc(hexCount, sizeof(H3Index));
        t_assertSuccess(
            H3_EXPORT(compactCells)(res0Hexes, compressed, hexCount));

        for (int i = 0; i < hexCount; i++) {
            // At resolution 0, it will be an exact copy.
            // The test is further optimizing that it will be in order (which
            // isn't guaranteed.)
            t_assert(compressed[i] == res0Hexes[i],
                     "got expected compressed result");
        }

        int64_t countUncompact;
        t_assertSuccess(H3_EXPORT(uncompactCellsSize)(compressed, hexCount, 0,
                                                      &countUncompact));
        H3Index *decompressed = calloc(countUncompact, sizeof(H3Index));
        t_assertSuccess(H3_EXPORT(uncompactCells)(compressed, hexCount,
                                                  decompressed, hexCount, 0));

        int count2 = 0;
        for (int i = 0; i < hexCount; i++) {
            if (decompressed[i] != 0) {
                count2++;
            }
        }
        t_assert(count2 == hexCount, "got expected uncompacted count");

        free(res0Hexes);
        free(compressed);
        free(decompressed);
    }

    TEST(uncompactable) {
        int hexCount = 3;
        int expectedCompactCount = 3;

        H3Index *compressed = calloc(hexCount, sizeof(H3Index));
        t_assertSuccess(
            H3_EXPORT(compactCells)(uncompactable, compressed, hexCount));

        int count = 0;
        for (int i = 0; i < hexCount; i++) {
            if (compressed[i] != 0) {
                count++;
            }
        }
        t_assert(count == expectedCompactCount, "got expected compacted count");

        int64_t countUncompact;
        t_assertSuccess(H3_EXPORT(uncompactCellsSize)(compressed, count, 9,
                                                      &countUncompact));
        H3Index *decompressed = calloc(countUncompact, sizeof(H3Index));
        t_assertSuccess(H3_EXPORT(uncompactCells)(compressed, count,
                                                  decompressed, hexCount, 9));

        int count2 = 0;
        for (int i = 0; i < hexCount; i++) {
            if (decompressed[i] != 0) {
                count2++;
            }
        }
        t_assert(count2 == hexCount, "got expected uncompacted count");

        free(compressed);
        free(decompressed);
    }

    TEST(compactCells_duplicate) {
        int numHex = 10;
        H3Index someHexagons[10] = {0};
        for (int i = 0; i < numHex; i++) {
            setH3Index(&someHexagons[i], 5, 0, 2);
        }
        H3Index compressed[10];

        t_assert(H3_EXPORT(compactCells)(someHexagons, compressed, numHex) ==
                     E_DUPLICATE_INPUT,
                 "compactCells fails on duplicate input");
    }

    TEST(compactCells_duplicateMinimum) {
        // Test that the minimum number of duplicate hexagons causes failure
        H3Index h3;
        int res = 10;
        // Arbitrary index
        setH3Index(&h3, res, 0, 2);

        int64_t arrSize;
        t_assertSuccess(H3_EXPORT(cellToChildrenSize)(h3, res + 1, &arrSize));
        arrSize++;
        H3Index *children = calloc(arrSize, sizeof(H3Index));

        t_assertSuccess(H3_EXPORT(cellToChildren)(h3, res + 1, children));
        // duplicate one index
        children[arrSize - 1] = children[0];

        H3Index *output = calloc(arrSize, sizeof(H3Index));

        H3Error compactCellsResult =
            H3_EXPORT(compactCells)(children, output, arrSize);
        t_assert(compactCellsResult == E_DUPLICATE_INPUT,
                 "compactCells fails on duplicate input (single duplicate)");

        free(output);
        free(children);
    }

    TEST(compactCells_duplicatePentagonLimit) {
        // Test that the minimum number of duplicate hexagons causes failure
        H3Index h3;
        int res = 10;
        // Arbitrary pentagon parent cell
        setH3Index(&h3, res, 4, 0);

        int64_t arrSize;
        t_assertSuccess(H3_EXPORT(cellToChildrenSize)(h3, res + 1, &arrSize));
        arrSize++;
        H3Index *children = calloc(arrSize, sizeof(H3Index));

        t_assertSuccess(H3_EXPORT(cellToChildren)(h3, res + 1, children));
        // duplicate one index
        t_assertSuccess(
            H3_EXPORT(cellToCenterChild)(h3, res + 1, &children[arrSize - 1]));

        H3Index *output = calloc(arrSize, sizeof(H3Index));

        H3Error compactCellsResult =
            H3_EXPORT(compactCells)(children, output, arrSize);
        t_assert(compactCellsResult == E_DUPLICATE_INPUT,
                 "compactCells fails on duplicate input (pentagon parent)");

        free(output);
        free(children);
    }

    TEST(compactCells_duplicateIgnored) {
        // Test that duplicated cells are not rejected by compactCells.
        // This is not necessarily desired - just asserting the
        // existing behavior.
        H3Index h3;
        int res = 10;
        // Arbitrary index
        setH3Index(&h3, res, 0, 2);

        int64_t arrSize;
        t_assertSuccess(H3_EXPORT(cellToChildrenSize)(h3, res + 1, &arrSize));
        H3Index *children = calloc(arrSize, sizeof(H3Index));

        t_assertSuccess(H3_EXPORT(cellToChildren)(h3, res + 1, children));
        // duplicate one index
        children[arrSize - 1] = children[0];

        H3Index *output = calloc(arrSize, sizeof(H3Index));

        t_assertSuccess(H3_EXPORT(compactCells)(children, output, arrSize));

        free(output);
        free(children);
    }

    TEST(compactCells_empty) {
        t_assert(H3_EXPORT(compactCells)(NULL, NULL, 0) == E_SUCCESS,
                 "compactCells succeeds on empty input");
    }

    TEST(compactCells_disparate) {
        // Exercises a case where compaction needs to be tested but none is
        // possible
        const int numHex = 7;
        H3Index disparate[] = {0, 0, 0, 0, 0, 0, 0};
        for (int i = 0; i < numHex; i++) {
            setH3Index(&disparate[i], 1, i, CENTER_DIGIT);
        }
        H3Index output[] = {0, 0, 0, 0, 0, 0, 0};

        t_assert(
            H3_EXPORT(compactCells)(disparate, output, numHex) == E_SUCCESS,
            "compactCells succeeds on disparate input");

        // Assumes that `output` is an exact copy of `disparate`, including
        // the ordering (which may not necessarily be the case)
        for (int i = 0; i < numHex; i++) {
            t_assert(disparate[i] == output[i], "output set equals input set");
        }
    }

    TEST(compactCells_reservedBitsSet) {
        const int numHex = 7;
        H3Index bad[] = {
            0x0010000000010000, 0x0180c6c6c6c61616, 0x1616ffffffffffff,
            0xffff8affffffffff, 0xffffffffffffc6c6, 0xffffffffffffffc6,
            0xc6c6c6c6c66fffe0,
        };
        H3Index output[] = {0, 0, 0, 0, 0, 0, 0};

        t_assert(H3_EXPORT(compactCells)(bad, output, numHex) == E_CELL_INVALID,
                 "compactCells returns E_CELL_INVALID on bad input");
    }

    TEST(compactCells_parentError) {
        const int numHex = 3;
        H3Index bad[] = {0, 0, 0};
        H3Index output[] = {0, 0, 0};
        H3_SET_RESOLUTION(bad[0], 10);
        H3_SET_RESOLUTION(bad[1], 5);

        t_assert(
            H3_EXPORT(compactCells)(bad, output, numHex) == E_RES_MISMATCH,
            "compactCells returns E_RES_MISMATCH on bad input (parent error)");
    }

    TEST(compactCells_parentError2) {
        // This test primarily ensures memory is not leaked upon invalid input,
        // and ensures coverage of a very particular error branch in
        // compactCells. The particular error code is not important.
        const int numHex = 43;
        H3Index bad[] = {0x2010202020202020,
                         0x2100000000,
                         0x7,
                         0x400000000,
                         0x20000000,
                         0x5000000000,
                         0x100321,
                         0x2100000000,
                         0x7,
                         0x400000000,
                         0x20000000,
                         0x2100000000,
                         0x7,
                         0x400000000,
                         0x20000000,
                         0x5000000000,
                         0x100321,
                         0x20000000,
                         0x5000000000,
                         0x100321,
                         0x2100000000,
                         0x7,
                         0x400000000,
                         0x5000000000,
                         0x100321,
                         0x2100000000,
                         0x7,
                         0x400000000,
                         0x20000000,
                         0x5000000000,
                         0x100321,
                         0x2100000000,
                         0x7,
                         0x400000000,
                         0x20000000,
                         0x5000000000,
                         0x100321,
                         0x20000000,
                         0x5000000000,
                         0x100321,
                         0x2100000000,
                         0x7,
                         0x400000000};
        H3Index output[43] = {0};
        t_assertSuccess(H3_EXPORT(compactCells)(bad, output, numHex));
    }

    TEST(compactCells_parentError3) {
        const int numHex = 3;
        H3Index bad[] = {0x81283ffffffffff, 0, 0};
        H3Index output[] = {0, 0, 0};

        t_assertSuccess(H3_EXPORT(compactCells)(bad, output, numHex));
        t_assert(output[0] == 0x81283ffffffffff,
                 "output contains expected cell");
        for (int i = 1; i < numHex; i++) {
            t_assert(output[i] == 0, "output contains nulls");
        }
    }

    TEST(compactCells_manyCells) {
        // 117,649 cells
        H3Index hexagon;
        t_assertSuccess(H3_EXPORT(cellToParent)(sunnyvale, 3, &hexagon));
        assertCompactsBack(&hexagon, 1, 9);

        H3Index pentagons[12];
        t_assertSuccess(H3_EXPORT(getPentagons)(3, pentagons));
        assertCompactsBack(pentagons, 12, 7);
    }

    TEST(compactCells_centerChildren) {
        // Only the coarse digits of these cells differ
        H3Index origin;
        t_assertSuccess(H3_EXPORT(cellToParent)(sunnyvale, 7, &origin));
        for (int res = 9; res <= MAX_H3_RES; res += 2) {
            int64_t numCells;
            H3Index *cells = centerChildrenOfDisk(origin, 60, res, &numCells);
            assertUnchanged(cells, numCells);
            free(cells);
        }
    }

    TEST(compactCells_sparseSiblings) {
        // Full sets of siblings that are far apart
        H3Index origin;
        t_assertSuccess(H3_EXPORT(cellToParent)(sunnyvale, 7, &origin));
        int64_t numParents;
        H3Index *parents = centerChildrenOfDisk(origin, 5, 14, &numParents);
        assertCompactsBack(parents, numParents, 15);

        // Each set with one of its cells repeated
        const int64_t numCells = numParents * 7 + 1;
        H3Index *cells = calloc(numCells, sizeof(H3Index));
        H3Index *out = calloc(numCells, sizeof(H3Index));
        t_assertSuccess(H3_EXPORT(uncompactCells)(parents, numParents, cells,
                                                  numCells, 15));
        for (int64_t i = 0; i < numCells - 1; i += 7) {
            cells[numCells - 1] = cells[i];
            t_assert(H3_EXPORT(compactCells)(cells, out, numCells) ==
                         E_DUPLICATE_INPUT,
                     "duplicate is rejected");
        }
        free(parents);
        free(cells);
        free(out);
    }

    TEST(compactCells_mixedResolutions) {
        int64_t numCells;
        t_assertSuccess(H3_EXPORT(maxGridDiskSize)(10, &numCells));
        H3Index *cells = calloc(numCells, sizeof(H3Index));
        H3Index *out = calloc(numCells, sizeof(H3Index));
        t_assertSuccess(H3_EXPORT(gridDisk)(sunnyvale, 10, cells));
        t_assertSuccess(H3_EXPORT(cellToParent)(cells[numCells - 1], 7,
                                                &cells[numCells - 1]));
        t_assert(
            H3_EXPORT(compactCells)(cells, out, numCells) == E_RES_MISMATCH,
            "coarser cell is rejected");
        free(cells);
        free(out);
    }

    TEST(compactCells_duplicateSparse) {
        // Like compactCells_duplicateIgnored, this asserts existing behavior
        H3Index origin;
        t_assertSuccess(H3_EXPORT(cellToParent)(sunnyvale, 7, &origin));
        int64_t numCells;
        H3Index *cells = centerChildrenOfDisk(origin, 10, 15, &numCells);
        cells[numCells - 1] = cells[1];
        assertUnchanged(cells, numCells);
        free(cells);
    }

    TEST(compactCells_duplicateIgnoredToRes0) {
        const int64_t numRes0 = 122;
        const int64_t numRes1 = 842;
        H3Index *cells0 = calloc(numRes0, sizeof(H3Index));
        H3Index *cells1 = calloc(numRes1, sizeof(H3Index));
        H3Index *out = calloc(numRes1, sizeof(H3Index));
        t_assertSuccess(H3_EXPORT(getRes0Cells)(cells0));
        t_assertSuccess(
            H3_EXPORT(uncompactCells)(cells0, numRes0, cells1, numRes1, 1));

        // Of the first cell's 7 children, leave out two and repeat one
        cells1[0] = cells1[2];
        cells1[1] = H3_NULL;
        t_assertSuccess(H3_EXPORT(compactCells)(cells1, out, numRes1));

        int64_t numOut0 = 0;
        for (int64_t i = 0; i < numRes1; i++) {
            if (out[i] != H3_NULL && H3_GET_RESOLUTION(out[i]) == 0) {
                t_assert(out[i] != cells0[0], "first cell is not covered");
                numOut0++;
            }
        }
        t_assert(numOut0 == numRes0 - 1, "all other cells are covered");
        free(cells0);
        free(cells1);
        free(out);
    }

    TEST(compactCells_invalidDigits) {
        // This asserts existing behavior: such cells are not rejected
        const int res = 9;
        H3Index origin;
        t_assertSuccess(H3_EXPORT(cellToParent)(sunnyvale, 7, &origin));
        int64_t numCells;
        H3Index *cells = centerChildrenOfDisk(origin, 2, res, &numCells);
        for (int r = 1; r <= res; r++) {
            H3Index invalidDigit = cells[0];
            H3_SET_INDEX_DIGIT(invalidDigit, r, INVALID_DIGIT);
            H3Index deletedDigit;
            setH3Index(&deletedDigit, res, 4, CENTER_DIGIT);
            H3_SET_INDEX_DIGIT(deletedDigit, r, K_AXES_DIGIT);
            const H3Index invalid[] = {invalidDigit, deletedDigit};
            for (int i = 0; i < 2; i++) {
                t_assert(!H3_EXPORT(isValidCell)(invalid[i]),
                         "cell is invalid");
                const H3Index valid = cells[3];
                cells[3] = invalid[i];
                assertUnchanged(cells, numCells);
                cells[3] = valid;
            }
        }
        free(cells);
    }

    TEST(compactCells_invalidSiblings) {
        // This asserts existing behavior for errors in a full set of siblings
        H3Index parents[2];
        t_assertSuccess(H3_EXPORT(cellToParent)(sunnyvale, 8, &parents[0]));
        setH3Index(&parents[1], 8, 4, CENTER_DIGIT);
        const Direction invalidDigits[2] = {INVALID_DIGIT, K_AXES_DIGIT};
        for (int i = 0; i < 2; i++) {
            H3Index cells[8] = {0};
            H3Index out[8] = {0};
            t_assertSuccess(H3_EXPORT(cellToChildren)(parents[i], 9, cells));
            t_assertSuccess(H3_EXPORT(compactCells)(cells, out, 8));
            t_assert(out[0] == parents[i], "siblings are compacted");

            cells[7] = cells[0];
            H3_SET_INDEX_DIGIT(cells[7], 9, invalidDigits[i]);
            t_assert(
                H3_EXPORT(compactCells)(cells, out, 8) == E_DUPLICATE_INPUT,
                "a child that does not exist is rejected");

            cells[7] = H3_NULL;
            for (int j = 0; j < 7; j++) {
                if (cells[j] != H3_NULL) H3_SET_RESERVED_BITS(cells[j], 1);
            }
            t_assert(H3_EXPORT(compactCells)(cells, out, 8) == E_CELL_INVALID,
                     "reserved bits are rejected");
        }
    }

    TEST(compactCells_zeros) {
        // A full set of siblings and other cells, with 0 between them
        H3Index parent;
        t_assertSuccess(H3_EXPORT(cellToParent)(sunnyvale, 8, &parent));
        H3Index cells[20] = {0};
        t_assertSuccess(H3_EXPORT(cellToChildren)(parent, 9, cells));
        cells[8] = uncompactable[0];
        cells[12] = uncompactable[1];
        cells[19] = uncompactable[2];
        H3Index out[20] = {0};
        t_assertSuccess(H3_EXPORT(compactCells)(cells, out, 20));
        const H3Index expected[20] = {uncompactable[0], uncompactable[1],
                                      uncompactable[2], parent};
        t_assert(memcmp(out, expected, sizeof(out)) == 0,
                 "got the expected cells without 0 between them");
    }

    TEST(compactCells_keepsOrder) {
        // The cells that stay at the input's resolution stay in its order
        int64_t numCells;
        t_assertSuccess(H3_EXPORT(maxGridDiskSize)(20, &numCells));
        H3Index *cells = calloc(numCells, sizeof(H3Index));
        t_assertSuccess(H3_EXPORT(gridDisk)(sunnyvale, 20, cells));
        shuffleCells(cells, numCells);
        H3Index *out = calloc(numCells, sizeof(H3Index));
        t_assertSuccess(H3_EXPORT(compactCells)(cells, out, numCells));
        int64_t numKept = 0;
        for (int64_t i = 0; i < numCells; i++) {
            if (cells[i] == out[numKept]) numKept++;
        }
        t_assert(numKept > 0 && numKept < numCells, "some cells are kept");
        t_assert(H3_GET_RESOLUTION(out[numKept]) == 8,
                 "coarser cells come after all kept cells");
        free(cells);
        free(out);
    }

    TEST(uncompactCells_wrongRes) {
        int numHex = 3;
        H3Index someHexagons[] = {0, 0, 0};
        for (int i = 0; i < numHex; i++) {
            setH3Index(&someHexagons[i], 5, i, 0);
        }

        int64_t sizeResult;
        t_assert(H3_EXPORT(uncompactCellsSize)(someHexagons, numHex, 4,
                                               &sizeResult) == E_RES_MISMATCH,
                 "uncompactCellsSize fails when given illogical resolutions");
        t_assert(H3_EXPORT(uncompactCellsSize)(someHexagons, numHex, -1,
                                               &sizeResult) == E_RES_MISMATCH,
                 "uncompactCellsSize fails when given illegal resolutions");
        t_assert(
            H3_EXPORT(uncompactCellsSize)(someHexagons, numHex, MAX_H3_RES + 1,
                                          &sizeResult) == E_RES_MISMATCH,
            "uncompactCellsSize fails when given resolutions beyond max");

        H3Index uncompressed[] = {0, 0, 0};
        H3Error uncompactCellsResult = H3_EXPORT(uncompactCells)(
            someHexagons, numHex, uncompressed, numHex, 0);
        t_assert(uncompactCellsResult == E_RES_MISMATCH,
                 "uncompactCells fails when given illogical resolutions");
        uncompactCellsResult = H3_EXPORT(uncompactCells)(
            someHexagons, numHex, uncompressed, numHex, 6);
        t_assert(uncompactCellsResult == E_MEMORY_BOUNDS,
                 "uncompactCells fails when given too little buffer");
        uncompactCellsResult = H3_EXPORT(uncompactCells)(
            someHexagons, numHex, uncompressed, numHex - 1, 5);
        t_assert(uncompactCellsResult == E_MEMORY_BOUNDS,
                 "uncompactCells fails when given too little buffer (same "
                 "resolution)");

        for (int i = 0; i < numHex; i++) {
            setH3Index(&someHexagons[i], MAX_H3_RES, i, 0);
        }
        uncompactCellsResult = H3_EXPORT(uncompactCells)(
            someHexagons, numHex, uncompressed, numHex * 7, MAX_H3_RES + 1);
        t_assert(uncompactCellsResult == E_RES_MISMATCH,
                 "uncompactCells fails when given resolutions beyond max");
    }

    TEST(someHexagon) {
        H3Index origin;
        setH3Index(&origin, 1, 5, 0);

        int64_t childrenSz;
        t_assertSuccess(
            H3_EXPORT(uncompactCellsSize)(&origin, 1, 2, &childrenSz));
        H3Index *children = calloc(childrenSz, sizeof(H3Index));
        t_assertSuccess(
            H3_EXPORT(uncompactCells)(&origin, 1, children, childrenSz, 2));

        H3Index *result = calloc(childrenSz, sizeof(H3Index));
        t_assertSuccess(H3_EXPORT(compactCells)(children, result, childrenSz));

        int found = 0;
        for (int i = 0; i < childrenSz; i++) {
            if (result[i] != 0) {
                found++;
                t_assert(result[i] == origin, "compacted to correct origin");
            }
        }
        t_assert(found == 1, "compacted to a single hexagon");

        free(children);
        free(result);
    }

    TEST(uncompactCells_empty) {
        int64_t uncompactSz;
        t_assertSuccess(
            H3_EXPORT(uncompactCellsSize)(NULL, 0, 0, &uncompactSz));
        t_assert(uncompactSz == 0, "uncompactCellsSize accepts empty input");
        t_assert(H3_EXPORT(uncompactCells)(NULL, 0, NULL, 0, 0) == E_SUCCESS,
                 "uncompactCells accepts empty input");
    }

    TEST(uncompactCells_onlyZero) {
        // uncompactCellsSize and uncompactCells both permit 0 indexes
        // in the input array, and skip them. When only a zero is
        // given, it's a no-op.

        H3Index origin = 0;

        int64_t childrenSz;
        t_assertSuccess(
            H3_EXPORT(uncompactCellsSize)(&origin, 1, 2, &childrenSz));
        H3Index *children = calloc(childrenSz, sizeof(H3Index));
        t_assertSuccess(
            H3_EXPORT(uncompactCells)(&origin, 1, children, childrenSz, 2));

        free(children);
    }

    TEST(uncompactCells_withZero) {
        // uncompactCellsSize and uncompactSize both permit 0 indexes
        // in the input array, and skip them.

        int64_t childrenSz;
        t_assertSuccess(H3_EXPORT(uncompactCellsSize)(uncompactableWithZero, 4,
                                                      10, &childrenSz));
        H3Index *children = calloc(childrenSz, sizeof(H3Index));
        t_assertSuccess(H3_EXPORT(uncompactCells)(uncompactableWithZero, 4,
                                                  children, childrenSz, 10));

        int found = 0;
        for (int i = 0; i < childrenSz; i++) {
            if (children[i] != 0) {
                found++;
            }
        }
        t_assert(found == childrenSz,
                 "uncompacted with zero to expected number of hexagons");

        free(children);
    }

    TEST(uncompactCells_sizeOverflow) {
        H3Index origin = 0x8019fffffffffff;
        size_t sz = 2000000;

        H3Index *data = calloc(sz, sizeof(H3Index));
        for (size_t i = 0; i < sz; i++) {
            data[i] = origin;
        }

        int64_t childrenSz;
        t_assert(H3_EXPORT(uncompactCellsSize)(data, sz, 15, &childrenSz) ==
                     E_MEMORY_ALLOC,
                 "uncompactCellsSize overflow");

        free(data);
    }

    TEST(pentagon) {
        H3Index pentagon;
        setH3Index(&pentagon, 1, 4, 0);

        int64_t childrenSz;
        t_assertSuccess(
            H3_EXPORT(uncompactCellsSize)(&pentagon, 1, 2, &childrenSz));
        H3Index *children = calloc(childrenSz, sizeof(H3Index));
        t_assertSuccess(
            H3_EXPORT(uncompactCells)(&pentagon, 1, children, childrenSz, 2));

        H3Index *result = calloc(childrenSz, sizeof(H3Index));
        t_assertSuccess(H3_EXPORT(compactCells)(children, result, childrenSz));

        int found = 0;
        for (int i = 0; i < childrenSz; i++) {
            if (result[i] != 0) {
                found++;
                t_assert(result[i] == pentagon,
                         "compacted to correct pentagon");
            }
        }
        t_assert(found == 1, "compacted to a single pentagon");

        free(children);
        free(result);
    }

    TEST(large_uncompact_size_hexagon) {
        H3Index cells[] = {0x806dfffffffffff};  // res 0 *hexagon*
        int res = 15;

        int64_t expected = 4747561509943L;  // 7^15
        int64_t out;
        t_assertSuccess(H3_EXPORT(uncompactCellsSize)(cells, 1, res, &out));

        t_assert(out == expected, "uncompactCells size needs 64 bit int");
    }

    TEST(large_uncompact_size_pentagon) {
        H3Index cells[] = {0x8009fffffffffff};  // res 0 *pentagon*
        int res = 15;

        int64_t expected = 3956301258286L;  // 1 + 5*(7^15 - 1)/6
        int64_t out;
        t_assertSuccess(H3_EXPORT(uncompactCellsSize)(cells, 1, res, &out));

        t_assert(out == expected, "uncompactCells size needs 64 bit int");
    }
}
