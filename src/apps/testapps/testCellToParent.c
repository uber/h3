/*
 * Copyright 2017-2018, 2020-2021 Uber Technologies, Inc.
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

#include "h3Index.h"
#include "test.h"

SUITE(cellToParent) {
    LatLng sf = {0.659966917655, 2 * 3.14159 - 2.1364398519396};

    TEST(ancestorsForEachRes) {
        H3Index child;
        H3Index comparisonParent;
        H3Index parent;

        for (int res = 1; res < 15; res++) {
            for (int step = 0; step < res; step++) {
                t_assertSuccess(H3_EXPORT(latLngToCell)(&sf, res, &child));
                t_assertSuccess(
                    H3_EXPORT(cellToParent)(child, res - step, &parent));
                t_assertSuccess(H3_EXPORT(latLngToCell)(&sf, res - step,
                                                        &comparisonParent));

                t_assert(parent == comparisonParent, "Got expected parent");
            }
        }
    }

    TEST(matchesDigitByDigit) {
        // cellToParent sets every digit below the parent resolution with one
        // mask. Check it against setting those digits one at a time, for
        // every pair of resolutions.
        H3Index child;
        H3Index parent;

        for (int res = 0; res <= MAX_H3_RES; res++) {
            t_assertSuccess(H3_EXPORT(latLngToCell)(&sf, res, &child));
            for (int parentRes = 0; parentRes <= res; parentRes++) {
                H3Index expected = child;
                H3_SET_RESOLUTION(expected, parentRes);
                for (int r = parentRes + 1; r <= res; r++) {
                    H3_SET_INDEX_DIGIT(expected, r, H3_DIGIT_MASK);
                }

                t_assertSuccess(
                    H3_EXPORT(cellToParent)(child, parentRes, &parent));
                t_assert(parent == expected, "Got expected parent");
                t_assert(H3_EXPORT(isValidCell)(parent), "Parent is valid");
            }
        }
    }

    TEST(finerDigitsUnchanged) {
        // Not a valid cell: the digits finer than resolution 5 are 0 where a
        // cell has 7. cellToParent does not validate its input, and only
        // changes the digits between the two resolutions.
        H3Index child;
        t_assertSuccess(H3_EXPORT(latLngToCell)(&sf, 5, &child));
        for (int r = 6; r <= MAX_H3_RES; r++) {
            H3_SET_INDEX_DIGIT(child, r, 0);
        }

        H3Index parent;
        t_assertSuccess(H3_EXPORT(cellToParent)(child, 2, &parent));
        t_assert(H3_GET_RESOLUTION(parent) == 2, "Parent has resolution 2");
        for (int r = 1; r <= 2; r++) {
            t_assert(
                H3_GET_INDEX_DIGIT(parent, r) == H3_GET_INDEX_DIGIT(child, r),
                "Digits of the parent are unchanged");
        }
        for (int r = 3; r <= 5; r++) {
            t_assert(H3_GET_INDEX_DIGIT(parent, r) == 7,
                     "Digits between the resolutions are 7");
        }
        for (int r = 6; r <= MAX_H3_RES; r++) {
            t_assert(H3_GET_INDEX_DIGIT(parent, r) == 0,
                     "Digits finer than the child are unchanged");
        }
    }

    TEST(invalidInputs) {
        H3Index child;
        t_assertSuccess(H3_EXPORT(latLngToCell)(&sf, 5, &child));

        H3Index parent;
        t_assert(H3_EXPORT(cellToParent)(child, 6, &parent) == E_RES_MISMATCH,
                 "Higher resolution fails");
        t_assert(H3_EXPORT(cellToParent)(child, -1, &parent) == E_RES_DOMAIN,
                 "Invalid resolution fails");
        t_assert(H3_EXPORT(cellToParent)(child, 15, &parent) == E_RES_MISMATCH,
                 "Invalid resolution fails");
        t_assert(H3_EXPORT(cellToParent)(child, 16, &parent) == E_RES_DOMAIN,
                 "Invalid resolution fails");
    }
}
