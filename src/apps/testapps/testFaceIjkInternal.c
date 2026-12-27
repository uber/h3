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

/** @file testFaceIjkInternal.c
 * @brief Tests the projection of points on the sphere onto icosahedron faces.
 */

#include "constants.h"
#include "coordijk.h"
#include "faceijk.h"
#include "test.h"
#include "vec3d.h"

SUITE(faceIjkInternal) {
    TEST(vec3ToFaceIjk_cellCenters) {
        // The center of a cell projects back to the face and coordinates of
        // that cell. _faceIjkToVec3 takes its axes from the azimuth table and
        // _vec3ToFaceIjk from the neighboring face centers, so this checks
        // one against the other on every face.
        for (int face = 0; face < NUM_ICOSA_FACES; face++) {
            for (int res = 0; res <= MAX_H3_RES; res++) {
                // the coarsest faces are only a few cells across
                int maxSum = res < 2 ? 1 : 3;
                for (int i = 0; i <= maxSum; i++) {
                    for (int j = 0; i + j <= maxSum; j++) {
                        for (int k = 0; i + j + k <= maxSum; k++) {
                            FaceIJK fijk = {face, {i, j, k}};
                            _ijkNormalize(&fijk.coord);
                            Vec3d center;
                            _faceIjkToVec3(&fijk, res, &center);

                            FaceIJK out;
                            _vec3ToFaceIjk(center, res, &out);
                            t_assert(out.face == face, "got expected face");
                            t_assert(_ijkMatches(&out.coord, &fijk.coord),
                                     "got expected coordinates");
                        }
                    }
                }
            }
        }
    }

    TEST(vec3ToFaceIjk_nearFaceCenter) {
        // A point just to one side of the edge two cells share is in the cell
        // on that side. Next to a face center at the finest resolution this
        // needs a projection that does not lose precision as the angle to
        // the face center goes to zero.
        const int res = MAX_H3_RES;
        // as a fraction of the distance between the two cell centers
        const double offset = 1e-5;
        const CoordIJK steps[] = {{1, 0, 0}, {0, 1, 0}, {0, 0, 1}};
        for (int face = 0; face < NUM_ICOSA_FACES; face++) {
            for (int i = 0; i <= 3; i++) {
                for (int j = 0; i + j <= 3; j++) {
                    for (int s = 0; s < 3; s++) {
                        FaceIJK a = {face, {i, j, 0}};
                        FaceIJK b = a;
                        _ijkAdd(&a.coord, &steps[s], &b.coord);
                        _ijkNormalize(&a.coord);
                        _ijkNormalize(&b.coord);
                        Vec3d centerA, centerB;
                        _faceIjkToVec3(&a, res, &centerA);
                        _faceIjkToVec3(&b, res, &centerB);

                        Vec3d nearA = vec3LinComb(0.5 + offset, centerA,
                                                  0.5 - offset, centerB);
                        vec3Normalize(&nearA);
                        FaceIJK out;
                        _vec3ToFaceIjk(nearA, res, &out);
                        t_assert(out.face == face, "got expected face");
                        t_assert(_ijkMatches(&out.coord, &a.coord),
                                 "point on the near side of the edge");

                        Vec3d nearB = vec3LinComb(0.5 - offset, centerA,
                                                  0.5 + offset, centerB);
                        vec3Normalize(&nearB);
                        _vec3ToFaceIjk(nearB, res, &out);
                        t_assert(out.face == face, "got expected face");
                        t_assert(_ijkMatches(&out.coord, &b.coord),
                                 "point on the far side of the edge");
                    }
                }
            }
        }
    }
}
