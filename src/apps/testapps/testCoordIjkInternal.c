/*
 * Copyright 2019 Uber Technologies, Inc.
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
 * @brief tests IJK grid functions
 *
 *  usage: `testCoordIjkInternal`
 */

#include "coordijk.h"
#include "test.h"

SUITE(coordIjkInternal) {
    TEST(_unitIjkToDigit) {
        CoordIJK zero = {0};
        CoordIJK i = {1, 0, 0};
        CoordIJK outOfRange = {2, 0, 0};
        CoordIJK unnormalizedZero = {2, 2, 2};

        t_assert(_unitIjkToDigit(&zero) == CENTER_DIGIT, "Unit IJK to zero");
        t_assert(_unitIjkToDigit(&i) == I_AXES_DIGIT, "Unit IJK to I axis");
        t_assert(_unitIjkToDigit(&outOfRange) == INVALID_DIGIT,
                 "Unit IJK out of range");
        t_assert(_unitIjkToDigit(&unnormalizedZero) == CENTER_DIGIT,
                 "Unnormalized unit IJK to zero");
    }

    TEST(_neighbor) {
        CoordIJK ijk = {0};

        CoordIJK zero = {0};
        CoordIJK i = {1, 0, 0};

        _neighbor(&ijk, CENTER_DIGIT);
        t_assert(_ijkMatches(&ijk, &zero), "Center neighbor is self");
        _neighbor(&ijk, I_AXES_DIGIT);
        t_assert(_ijkMatches(&ijk, &i), "I neighbor as expected");
        _neighbor(&ijk, INVALID_DIGIT);
        t_assert(_ijkMatches(&ijk, &i), "Invalid neighbor is self");
    }

    TEST(_roundDiv7) {
        for (int n = -10000; n <= 10000; n++) {
            t_assert(_roundDiv7(n) == (int)lround(n * M_ONESEVENTH),
                     "matches floating point rounding");
        }
        t_assert(_roundDiv7(INT32_MAX - 3) == 306783378,
                 "matches at the largest supported input");
        t_assert(_roundDiv7(-(INT32_MAX - 3)) == -306783378,
                 "matches at the smallest tested input");
    }

    TEST(_roundDiv7Wide) {
        for (int n = -10000; n <= 10000; n++) {
            t_assert(_roundDiv7Wide(n) == (int)lround(n * M_ONESEVENTH),
                     "matches floating point rounding");
        }
        // Unlike _roundDiv7, defined up to the ends of the range of int
        for (int offset = 0; offset <= 10000; offset++) {
            int high = INT32_MAX - offset;
            int low = INT32_MIN + offset;
            t_assert(_roundDiv7Wide(high) == (int)lround(high * M_ONESEVENTH),
                     "matches floating point rounding near INT32_MAX");
            t_assert(_roundDiv7Wide(low) == (int)lround(low * M_ONESEVENTH),
                     "matches floating point rounding near INT32_MIN");
        }
    }

    TEST(_upAp7Checked_matchesUpAp7) {
        for (int i = 0; i <= 60; i++) {
            for (int j = 0; j <= 60; j++) {
                for (int k = 0; k <= 2; k++) {
                    CoordIJK checked = {i, j, k};
                    CoordIJK unchecked = {i, j, k};
                    t_assertSuccess(_upAp7Checked(&checked));
                    _upAp7(&unchecked);
                    t_assert(_ijkMatches(&checked, &unchecked),
                             "_upAp7Checked matches _upAp7");

                    _setIJK(&checked, i, j, k);
                    _setIJK(&unchecked, i, j, k);
                    t_assertSuccess(_upAp7rChecked(&checked));
                    _upAp7r(&unchecked);
                    t_assert(_ijkMatches(&checked, &unchecked),
                             "_upAp7rChecked matches _upAp7r");
                }
            }
        }
    }

    TEST(_upAp7Checked_largestInput) {
        // (i * 3) - j is INT32_MAX - 1 here: adding 3 to round it would
        // overflow an int.
        CoordIJK ijk = {INT32_MAX / 3, 0, 0};
        CoordIJK expected = {306783378, 102261126, 0};
        t_assertSuccess(_upAp7Checked(&ijk));
        t_assert(_ijkMatches(&ijk, &expected), "matches at the largest input");
    }

    TEST(_upAp7rChecked_largestInput) {
        // (j * 3) - i is INT32_MAX - 1 here: adding 3 to round it would
        // overflow an int.
        CoordIJK ijk = {0, INT32_MAX / 3, 0};
        CoordIJK expected = {102261126, 306783378, 0};
        t_assertSuccess(_upAp7rChecked(&ijk));
        t_assert(_ijkMatches(&ijk, &expected), "matches at the largest input");
    }

    TEST(_upAp7Checked) {
        CoordIJK ijk;

        _setIJK(&ijk, 0, 0, 0);
        t_assertSuccess(_upAp7Checked(&ijk));
        _setIJK(&ijk, INT32_MAX, 0, 0);
        t_assert(_upAp7Checked(&ijk) == E_FAILED, "i + i overflows");
        _setIJK(&ijk, INT32_MAX / 2, 0, 0);
        t_assert(_upAp7Checked(&ijk) == E_FAILED, "i * 3 overflows");
        _setIJK(&ijk, 0, INT32_MAX, 0);
        t_assert(_upAp7Checked(&ijk) == E_FAILED, "j + j overflows");
        // This input should be invalid because j < 0
        _setIJK(&ijk, INT32_MAX / 3, -2, 0);
        t_assert(_upAp7Checked(&ijk) == E_FAILED, "(i * 3) - j overflows");
        _setIJK(&ijk, INT32_MAX / 3, INT32_MAX / 2, 0);
        t_assert(_upAp7Checked(&ijk) == E_FAILED, "i + (j * 2) overflows");
        // This input should be invalid because j < 0
        _setIJK(&ijk, -1, 0, 0);
        t_assert(_upAp7Checked(&ijk) == E_SUCCESS, "i < 0 succeeds");
    }

    TEST(_upAp7rChecked) {
        CoordIJK ijk;

        _setIJK(&ijk, 0, 0, 0);
        t_assertSuccess(_upAp7rChecked(&ijk));
        _setIJK(&ijk, INT32_MAX, 0, 0);
        t_assert(_upAp7rChecked(&ijk) == E_FAILED, "i + i overflows");
        _setIJK(&ijk, 0, INT32_MAX, 0);
        t_assert(_upAp7rChecked(&ijk) == E_FAILED, "j + j overflows");
        _setIJK(&ijk, 0, INT32_MAX / 2, 0);
        t_assert(_upAp7rChecked(&ijk) == E_FAILED, "3 * j overflows");
        _setIJK(&ijk, INT32_MAX / 2, INT32_MAX / 3, 0);
        t_assert(_upAp7rChecked(&ijk) == E_FAILED, "(i * 2) + j overflows");
        // This input should be invalid because i < 0
        _setIJK(&ijk, -2, INT32_MAX / 3, 0);
        t_assert(_upAp7rChecked(&ijk) == E_FAILED, "(j * 3) - 1 overflows");
        // This input should be invalid because j < 0
        _setIJK(&ijk, -1, 0, 0);
        t_assert(_upAp7rChecked(&ijk) == E_SUCCESS, "i < 0 succeeds");
    }
}
