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
#include "h3Index.h"
#include "test.h"
#include "vec3d.h"

SUITE(faceIjkInternal) {
    TEST(vec3ToFaceIjk_cellCenters) {
        // The center of a cell projects back to the face and coordinates of
        // that cell, on every face.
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

    TEST(faceIjkToVec3_faceCornersAndEdges) {
        // The corners of a face and the midpoints of its edges are cell
        // centers in every Class II resolution. A corner belongs to five
        // faces and an edge to two, and each of those faces must put the
        // point at the same place on the sphere.
        int maxDim = 2;
        for (int res = 0; res <= MAX_H3_RES; res += 2) {
            Vec3d corners[NUM_ICOSA_FACES * 3];
            Vec3d midpoints[NUM_ICOSA_FACES * 3];
            for (int face = 0; face < NUM_ICOSA_FACES; face++) {
                FaceIJK corner[3] = {{face, {maxDim, 0, 0}},
                                     {face, {0, maxDim, 0}},
                                     {face, {0, 0, maxDim}}};
                FaceIJK midpoint[3] = {{face, {maxDim / 2, maxDim / 2, 0}},
                                       {face, {0, maxDim / 2, maxDim / 2}},
                                       {face, {maxDim / 2, 0, maxDim / 2}}};
                for (int n = 0; n < 3; n++) {
                    _faceIjkToVec3(&corner[n], res, &corners[face * 3 + n]);
                    _faceIjkToVec3(&midpoint[n], res, &midpoints[face * 3 + n]);
                }
                // the i, j and k corners are counter-clockwise seen from
                // outside the sphere
                t_assert(
                    vec3Dot(vec3Cross(corners[face * 3], corners[face * 3 + 1]),
                            corners[face * 3 + 2]) > 0.0,
                    "face corners are counter-clockwise");
            }
            for (int a = 0; a < NUM_ICOSA_FACES * 3; a++) {
                int sameCorner = 0;
                int sameMidpoint = 0;
                for (int b = 0; b < NUM_ICOSA_FACES * 3; b++) {
                    if (vec3DistSq(corners[a], corners[b]) < 1e-28)
                        sameCorner++;
                    if (vec3DistSq(midpoints[a], midpoints[b]) < 1e-28)
                        sameMidpoint++;
                }
                t_assert(sameCorner == 5, "five faces agree on a corner");
                t_assert(sameMidpoint == 2, "two faces agree on an edge");
            }
            maxDim *= 7;
        }
    }

    TEST(faceIjkToVec3_centerChild) {
        // A cell and its center child at the next resolution have the same
        // center. The child is in a grid that is finer by sqrt(7) and rotated
        // one way or the other, so this checks the scale and the Class III
        // rotation of every resolution against its neighbors.
        for (int face = 0; face < NUM_ICOSA_FACES; face++) {
            for (int res = 0; res < MAX_H3_RES; res++) {
                // the coarsest faces are only a few cells across
                int maxSum = res < 2 ? 1 : 3;
                for (int i = 0; i <= maxSum; i++) {
                    for (int j = 0; i + j <= maxSum; j++) {
                        for (int k = 0; i + j + k <= maxSum; k++) {
                            FaceIJK fijk = {face, {i, j, k}};
                            _ijkNormalize(&fijk.coord);
                            Vec3d center;
                            _faceIjkToVec3(&fijk, res, &center);
                            t_assert(fabs(vec3Norm(center) - 1.0) < 1e-15,
                                     "cell center is a unit vector");

                            FaceIJK child = fijk;
                            if (isResolutionClassIII(res + 1)) {
                                _downAp7(&child.coord);
                            } else {
                                _downAp7r(&child.coord);
                            }
                            Vec3d childCenter;
                            _faceIjkToVec3(&child, res + 1, &childCenter);
                            t_assert(
                                vec3DistSq(center, childCenter) < 1e-28,
                                "center child has the center of its parent");
                        }
                    }
                }
            }
        }
    }
}
