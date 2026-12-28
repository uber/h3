/*
 * Copyright 2022 Uber Technologies, Inc.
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
/** @file
 * @brief tests H3 functions `cellToChildPos` and `childPosToCell`
 *
 *  usage: `testCellToChildPos`
 */

#include <stdlib.h>

#include "h3Index.h"
#include "h3api.h"
#include "mathExtensions.h"
#include "test.h"
#include "utility.h"

static void childPos_assertions(H3Index h3) {
    int parentRes = H3_GET_RESOLUTION(h3);

    for (int resolutionOffset = 0; resolutionOffset < 4; resolutionOffset++) {
        int childRes = parentRes + resolutionOffset;
        int64_t numChildren;
        t_assertSuccess(
            H3_EXPORT(cellToChildrenSize)(h3, childRes, &numChildren));

        H3Index *children = calloc(numChildren, sizeof(H3Index));
        t_assertSuccess(H3_EXPORT(cellToChildren)(h3, childRes, children));

        int64_t childPos;
        H3Index cell;
        for (int64_t i = 0; i < numChildren; i++) {
            // Test cellToChildPos
            t_assertSuccess(
                H3_EXPORT(cellToChildPos)(children[i], parentRes, &childPos));
            t_assert(childPos == i, "childPos matches iteration index");
            // Test childPosToCell
            t_assertSuccess(
                H3_EXPORT(childPosToCell)(childPos, h3, childRes, &cell));
            t_assert(cell == children[i], "cell matches expected");
        }

        free(children);
    }
}

/**
 * Check one position among the children of `parent` at `childRes`, without
 * listing the children: the cell at that position is a valid child of the
 * parent, converts back to the same position, and comes after the cell at the
 * previous position.
 */
static void childPos_assertPosition(H3Index parent, int childRes,
                                    int64_t childPos) {
    int parentRes = H3_GET_RESOLUTION(parent);

    H3Index cell;
    t_assertSuccess(
        H3_EXPORT(childPosToCell)(childPos, parent, childRes, &cell));
    t_assert(H3_EXPORT(isValidCell)(cell), "cell is valid");
    t_assert(H3_GET_RESOLUTION(cell) == childRes, "cell has the resolution");

    H3Index cellParent;
    t_assertSuccess(H3_EXPORT(cellToParent)(cell, parentRes, &cellParent));
    t_assert(cellParent == parent, "cell is a child of the parent");

    int64_t roundTrip;
    t_assertSuccess(H3_EXPORT(cellToChildPos)(cell, parentRes, &roundTrip));
    t_assert(roundTrip == childPos, "cell converts back to the position");

    if (!H3_EXPORT(isPentagon)(parent)) {
        // The digits of a hexagon's child are the base 7 digits of the
        // position, most significant first.
        for (int r = parentRes + 1; r <= childRes; r++) {
            int64_t digit = (childPos / _ipow(7, childRes - r)) % 7;
            t_assert(H3_GET_INDEX_DIGIT(cell, r) == digit,
                     "digit matches the base 7 digit of the position");
        }
    }

    if (childPos > 0) {
        H3Index previous;
        t_assertSuccess(H3_EXPORT(childPosToCell)(childPos - 1, parent,
                                                  childRes, &previous));
        t_assert(previous < cell, "positions are in index order");
    }
}

/**
 * Check positions spread over the children of `parent` at every finer
 * resolution, including the first, the last, and those on either side of
 * each power of 7 and each count of pentagon children.
 */
static void childPos_assertSampledPositions(H3Index parent) {
    int parentRes = H3_GET_RESOLUTION(parent);

    for (int childRes = parentRes; childRes <= MAX_H3_RES; childRes++) {
        int64_t numChildren;
        t_assertSuccess(
            H3_EXPORT(cellToChildrenSize)(parent, childRes, &numChildren));

        childPos_assertPosition(parent, childRes, 0);
        childPos_assertPosition(parent, childRes, numChildren / 2);
        childPos_assertPosition(parent, childRes, numChildren - 1);

        for (int n = 0; n <= childRes - parentRes; n++) {
            int64_t hexChildren = _ipow(7, n);
            int64_t pentChildren = 1 + 5 * (hexChildren - 1) / 6;
            int64_t positions[] = {
                hexChildren - 1,  hexChildren,         hexChildren + 1,
                pentChildren - 1, pentChildren,        pentChildren + 1,
                2 * hexChildren,  3 * hexChildren - 1, 6 * hexChildren - 1};
            for (size_t i = 0; i < sizeof(positions) / sizeof(positions[0]);
                 i++) {
                if (positions[i] >= 0 && positions[i] < numChildren) {
                    childPos_assertPosition(parent, childRes, positions[i]);
                }
            }
        }

        H3Index cell;
        t_assert(H3_EXPORT(childPosToCell)(numChildren, parent, childRes,
                                           &cell) == E_DOMAIN,
                 "position past the last child is an error");
    }
}

SUITE(cellToChildPos) {
    TEST(childPos_allResolutions) {
        // A hexagon, a pentagon, and a hexagon child of a pentagon, at every
        // resolution, with children at every finer resolution. The exhaustive
        // test below only reaches children up to 3 resolutions finer.
        H3Index hexagon = 0x8f283080dcb019a;
        H3Index pentagon = 0x8f0800000000000;
        H3Index pentagonChild = 0x8f0800000000002;

        for (int parentRes = 0; parentRes <= MAX_H3_RES; parentRes++) {
            H3Index parent;
            t_assertSuccess(
                H3_EXPORT(cellToParent)(hexagon, parentRes, &parent));
            childPos_assertSampledPositions(parent);

            t_assertSuccess(
                H3_EXPORT(cellToParent)(pentagon, parentRes, &parent));
            t_assert(H3_EXPORT(isPentagon)(parent), "parent is a pentagon");
            childPos_assertSampledPositions(parent);

            t_assertSuccess(
                H3_EXPORT(cellToParent)(pentagonChild, parentRes, &parent));
            childPos_assertSampledPositions(parent);
        }
    }

    TEST(childPos_correctness) {
        iterateAllIndexesAtRes(0, childPos_assertions);
        iterateAllIndexesAtRes(1, childPos_assertions);
        iterateAllIndexesAtRes(2, childPos_assertions);
    }

    TEST(cellToChildPos_res_errors) {
        int64_t childPos;
        // random res 8 cell
        H3Index child = 0x88283080ddfffff;
        t_assert(
            H3_EXPORT(cellToChildPos)(child, -1, &childPos) == E_RES_DOMAIN,
            "error matches expected for invalid res");
        t_assert(
            H3_EXPORT(cellToChildPos)(child, 42, &childPos) == E_RES_DOMAIN,
            "error matches expected for invalid res");
        t_assert(
            H3_EXPORT(cellToChildPos)(child, 9, &childPos) == E_RES_MISMATCH,
            "error matches expected for parent res finer than child");
    }

    TEST(childPosToCell_res_errors) {
        H3Index cell;
        // random res 8 cell
        H3Index parent = 0x88283080ddfffff;
        int64_t childPos = 27;
        t_assert(H3_EXPORT(childPosToCell)(childPos, parent, 42, &cell) ==
                     E_RES_DOMAIN,
                 "error matches expected for invalid res");
        t_assert(H3_EXPORT(childPosToCell)(childPos, parent, -1, &cell) ==
                     E_RES_DOMAIN,
                 "error matches expected for invalid res");
        t_assert(H3_EXPORT(childPosToCell)(childPos, parent, 7, &cell) ==
                     E_RES_MISMATCH,
                 "error matches expected for child res coarser than parent");
    }

    TEST(childPosToCell_childPos_errors) {
        H3Index cell;
        // random res 8 cell
        H3Index parent = 0x88283080ddfffff;
        int res = 10;
        t_assert(H3_EXPORT(childPosToCell)(-1, parent, res, &cell) == E_DOMAIN,
                 "error matches expected for negative childPos");

        // res is two steps down, so max valid child pos is 48
        t_assert(H3_EXPORT(childPosToCell)(48, parent, res, &cell) == E_SUCCESS,
                 "No error for max valid child pos");
        t_assert(H3_EXPORT(childPosToCell)(49, parent, res, &cell) == E_DOMAIN,
                 "error matches expected for childPos greater than max");
    }

    TEST(cellToChildPos_invalid_digit) {
        // random res 8 cell
        H3Index child = 0x88283080ddfffff;
        H3_SET_INDEX_DIGIT(child, 6, INVALID_DIGIT);

        int64_t childPos;
        t_assert(
            H3_EXPORT(cellToChildPos)(child, 0, &childPos) == E_CELL_INVALID,
            "error matches expected for invalid cell");
    }

    TEST(cellToChildPos_invalid_pentagon_digit) {
        // Res 7 hexagon child of a pentagon
        H3Index child = 0x870800006ffffff;
        H3_SET_INDEX_DIGIT(child, 7, INVALID_DIGIT);

        int64_t childPos;
        t_assert(
            H3_EXPORT(cellToChildPos)(child, 0, &childPos) == E_CELL_INVALID,
            "error matches expected for invalid cell");
    }

    TEST(cellToChildPos_invalid_pentagon_kaxis) {
        H3Index child;
        // Create a res 8 index located in a deleted subsequence of a pentagon.
        setH3Index(&child, 8, 4, K_AXES_DIGIT);

        int64_t childPos;
        t_assert(
            H3_EXPORT(cellToChildPos)(child, 0, &childPos) == E_CELL_INVALID,
            "error matches expected for invalid cell");
    }
}
