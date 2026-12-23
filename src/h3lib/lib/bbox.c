/*
 * Copyright 2016-2021 Uber Technologies, Inc.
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
/** @file bbox.c
 * @brief   Geographic bounding box functions
 */

#include "bbox.h"

#include <float.h>
#include <math.h>
#include <stdbool.h>

#include "constants.h"
#include "h3Index.h"
#include "latLng.h"

/**
 * Width of the bounding box, in rads
 * @param  bbox Bounding box to inspect
 * @return      width, in rads
 */
double bboxWidthRads(const BBox *bbox) {
    return bboxIsTransmeridian(bbox) ? bbox->east - bbox->west + M_2PI
                                     : bbox->east - bbox->west;
}

/**
 * Height of the bounding box
 * @param  bbox Bounding box to inspect
 * @return      height, in rads
 */
double bboxHeightRads(const BBox *bbox) { return bbox->north - bbox->south; }

/**
 * Whether the given bounding box crosses the antimeridian
 * @param  bbox Bounding box to inspect
 * @return      is transmeridian
 */
bool bboxIsTransmeridian(const BBox *bbox) { return bbox->east < bbox->west; }

/**
 * Get the center of a bounding box
 * @param bbox   Input bounding box
 * @param center Output center coordinate
 */
void bboxCenter(const BBox *bbox, LatLng *center) {
    center->lat = (bbox->north + bbox->south) * 0.5;
    // If the bbox crosses the antimeridian, shift east 360 degrees
    double east = bboxIsTransmeridian(bbox) ? bbox->east + M_2PI : bbox->east;
    center->lng = constrainLng((east + bbox->west) * 0.5);
}

/**
 * Whether the bounding box contains a given point
 * @param  bbox  Bounding box
 * @param  point Point to test
 * @return       Whether the point is contained
 */
bool bboxContains(const BBox *bbox, const LatLng *point) {
    return point->lat >= bbox->south && point->lat <= bbox->north &&
           (bboxIsTransmeridian(bbox) ?
                                      // transmeridian case
                (point->lng >= bbox->west || point->lng <= bbox->east)
                                      :
                                      // standard case
                (point->lng >= bbox->west && point->lng <= bbox->east));
}

/**
 * Whether two bounding boxes overlap
 * @param  a First bounding box
 * @param  b Second bounding box
 * @return   Whether the bounding boxes overlap
 */
bool bboxOverlapsBBox(const BBox *a, const BBox *b) {
    // Check whether latitude coords overlap
    if (a->north < b->south || a->south > b->north) {
        return false;
    }

    // Check whether longitude coords overlap, accounting for transmeridian
    // bboxes
    LongitudeNormalization aNormalization;
    LongitudeNormalization bNormalization;
    bboxNormalization(a, b, &aNormalization, &bNormalization);

    if (normalizeLng(a->east, aNormalization) <
            normalizeLng(b->west, bNormalization) ||
        normalizeLng(a->west, aNormalization) >
            normalizeLng(b->east, bNormalization)) {
        return false;
    }

    return true;
}

/**
 * Whether one bounding box contains another
 * @param  a First bounding box
 * @param  b Second bounding box
 * @return   Whether a contains b
 */
bool bboxContainsBBox(const BBox *a, const BBox *b) {
    // Check whether latitude coords are contained
    if (a->north < b->north || a->south > b->south) {
        return false;
    }
    // Check whether longitude coords are contained
    // Account for transmeridian bboxes
    LongitudeNormalization aNormalization;
    LongitudeNormalization bNormalization;
    bboxNormalization(a, b, &aNormalization, &bNormalization);
    return normalizeLng(a->west, aNormalization) <=
               normalizeLng(b->west, bNormalization) &&
           normalizeLng(a->east, aNormalization) >=
               normalizeLng(b->east, bNormalization);
}

/**
 * Whether two bounding boxes are strictly equal
 * @param  b1 Bounding box 1
 * @param  b2 Bounding box 2
 * @return    Whether the boxes are equal
 */
bool bboxEquals(const BBox *b1, const BBox *b2) {
    return b1->north == b2->north && b1->south == b2->south &&
           b1->east == b2->east && b1->west == b2->west;
}

CellBoundary bboxToCellBoundary(const BBox *bbox) {
    // Convert bbox to cell boundary, CCW vertex order
    CellBoundary bboxBoundary = {.numVerts = 4,
                                 .verts = {{bbox->north, bbox->east},
                                           {bbox->north, bbox->west},
                                           {bbox->south, bbox->west},
                                           {bbox->south, bbox->east}}};
    return bboxBoundary;
}

/**
 * _hexRadiusKm returns the radius of a given hexagon in Km
 *
 * @param h3Index the index of the hexagon
 * @return the radius of the hexagon in Km
 */
double _hexRadiusKm(H3Index h3Index) {
    // There is probably a cheaper way to determine the radius of a
    // hexagon, but this way is conceptually simple
    LatLng h3Center;
    CellBoundary h3Boundary;
    H3_EXPORT(cellToLatLng)(h3Index, &h3Center);
    H3_EXPORT(cellToBoundary)(h3Index, &h3Boundary);
    return H3_EXPORT(greatCircleDistanceKm)(&h3Center, h3Boundary.verts);
}

/**
 * pentagonRadiusKm returns the radius in km of a pentagon at the given
 * resolution, which is the most-distorted (smallest) cell at that resolution
 * and is used as the basis for the sizing estimates below. All pentagons at a
 * resolution share the same radius, so the values are precomputed with
 * `_hexRadiusKm(getPentagons(res)[0])` and frozen here so the size estimates
 * are the same on every platform; see testBBoxInternal for the check that the
 * table matches the computed value.
 * @param res Resolution
 * @param out Pentagon radius in km
 * @return E_RES_DOMAIN if the resolution is out of range
 */
H3Error pentagonRadiusKm(int res, double *out) {
    static const double radii[] = {
        1036.8608883908707,    352.38042092835178,   137.46443347244914,
        48.675383061726158,    19.418771575016173,   6.9201111097628285,
        2.7696466086906253,    0.98790479085671501,  0.39557272779273944,
        0.14111533138635762,   0.056508531105417925, 0.020159048894566572,
        0.0080726093703533675, 0.002879858326408549, 0.001153229135046892,
        0.00041140821069532511};
    if (res < 0 || res > MAX_H3_RES) {
        return E_RES_DOMAIN;
    }
    *out = radii[res];
    return E_SUCCESS;
}

/**
 * bboxHexEstimate returns an estimated number of hexagons that fit
 *                 within the cartesian-projected bounding box
 *
 * @param bbox the bounding box to estimate the hexagon fill level
 * @param res the resolution of the H3 hexagons to fill the bounding box
 * @param out the estimated number of hexagons to fill the bounding box
 * @return E_SUCCESS (0) on success, or another value otherwise.
 */
H3Error bboxHexEstimate(const BBox *bbox, int res, int64_t *out) {
    // Get the area of the pentagon as the maximally-distorted area possible
    double radiusKm;
    H3Error radiusErr = pentagonRadiusKm(res, &radiusKm);
    if (radiusErr) {
        return radiusErr;
    }
    // Area of a regular hexagon is 3/2*sqrt(3) * r * r
    // The pentagon has the most distortion (smallest edges) and shares its
    // edges with hexagons, so the most-distorted hexagons have this area,
    // shrunk by 20% off chance that the bounding box perfectly bounds a
    // pentagon.
    double pentagonAreaKm2 = 0.8 * (2.59807621135 * radiusKm * radiusKm);

    // Then get the area of the bounding box of the geoloop in question
    LatLng p1, p2;
    p1.lat = bbox->north;
    p1.lng = bbox->east;
    p2.lat = bbox->south;
    p2.lng = bbox->west;
    double d = H3_EXPORT(greatCircleDistanceKm)(&p1, &p2);
    double lngDiff = fabs(p1.lng - p2.lng);
    double latDiff = fabs(p1.lat - p2.lat);
    if (lngDiff == 0 || latDiff == 0) {
        return E_FAILED;
    }
    double length = fmax(lngDiff, latDiff);
    double width = fmin(lngDiff, latDiff);
    double ratio = length / width;
    // Derived constant based on: https://math.stackexchange.com/a/1921940
    // Clamped to 3 as higher values tend to rapidly drag the estimate to zero.
    double a = d * d / fmin(3.0, ratio);
    // A great-circle diagonal can cut across a wide latitude band. Bound
    // its area estimate below by the spherical area of the bounding box:
    // R^2 * longitude width * (sin(north) - sin(south)).
    double stripScale = EARTH_RADIUS_KM * EARTH_RADIUS_KM * bboxWidthRads(bbox);
    if (a < stripScale * latDiff) {
        // The half-angle form stays accurate for thin bands near a pole.
        double sinLatDiff =
            2 * sin(latDiff / 2) * cos((bbox->north + bbox->south) / 2);
        a = fmax(a, stripScale * sinLatDiff);
    }

    // Divide the two to get an estimate of the number of hexagons needed
    double estimateDouble = ceil(a / pentagonAreaKm2);
    // 2^63 is exactly representable as a double; INT64_MAX rounds up to it.
    if (!(estimateDouble >= 0 && estimateDouble < 0x1p63)) {
        return E_FAILED;
    }
    int64_t estimate = (int64_t)estimateDouble;
    if (estimate == 0) estimate = 1;
    *out = estimate;
    return E_SUCCESS;
}

/**
 * lineHexEstimate returns an estimated number of hexagons that trace
 *                 the cartesian-projected line
 *
 * @param origin the origin coordinates
 * @param destination the destination coordinates
 * @param res the resolution of the H3 hexagons to trace the line
 * @param out Out parameter for the estimated number of hexagons required to
 * trace the line
 * @return E_SUCCESS (0) on success or another value otherwise.
 */
H3Error lineHexEstimate(const LatLng *origin, const LatLng *destination,
                        int res, int64_t *out) {
    // Get the area of the pentagon as the maximally-distorted area possible
    double radiusKm;
    H3Error radiusErr = pentagonRadiusKm(res, &radiusKm);
    if (radiusErr) {
        return radiusErr;
    }

    double dist = H3_EXPORT(greatCircleDistanceKm)(origin, destination);
    double distCeil = ceil(dist / (2 * radiusKm));
    if (!isfinite(distCeil)) {
        return E_FAILED;
    }
    int64_t estimate = (int64_t)distCeil;
    if (estimate == 0) estimate = 1;
    *out = estimate;
    return E_SUCCESS;
}

/**
 * Scale a given bounding box by some factor. Scales both width and height
 * by the factor, rather than scaling area, which will scale at scale^2.
 * Note that this function is meant to handle bounding boxes and scales,
 * within a reasonable domain, and does not guarantee reasonable results for
 * extreme values.
 * @param bbox Bounding box to scale, in-place
 * @param scale Scale factor
 */
void scaleBBox(BBox *bbox, double scale) {
    double width = bboxWidthRads(bbox);
    double height = bboxHeightRads(bbox);
    double widthBuffer = (width * scale - width) * 0.5;
    double heightBuffer = (height * scale - height) * 0.5;
    // Scale north and south, clamping to latitude domain
    bbox->north += heightBuffer;
    if (bbox->north > M_PI_2) bbox->north = M_PI_2;
    bbox->south -= heightBuffer;
    if (bbox->south < -M_PI_2) bbox->south = -M_PI_2;
    // Scale east and west, clamping to longitude domain
    bbox->east += widthBuffer;
    if (bbox->east > M_PI) bbox->east -= M_2PI;
    if (bbox->east < -M_PI) bbox->east += M_2PI;
    bbox->west -= widthBuffer;
    if (bbox->west > M_PI) bbox->west -= M_2PI;
    if (bbox->west < -M_PI) bbox->west += M_2PI;
}

/**
 * Determine the longitude normalization scheme for two bounding boxes, either
 * or both of which might cross the antimeridian. The goal is to transform
 * longitudes in one or both boxes so that they are in the same frame of
 * reference and can be operated on with standard Cartesian functions.
 * @param a              First bounding box
 * @param b              Second bounding box
 * @param aNormalization Output: Normalization for longitudes in the first box
 * @param bNormalization Output: Normalization for longitudes in the second box
 */
void bboxNormalization(const BBox *a, const BBox *b,
                       LongitudeNormalization *aNormalization,
                       LongitudeNormalization *bNormalization) {
    bool aIsTransmeridian = bboxIsTransmeridian(a);
    bool bIsTransmeridian = bboxIsTransmeridian(b);
    bool aToBTrendsEast = a->west - b->east < b->west - a->east;
    // If neither is transmeridian, no normalization.
    // If both are transmeridian, normalize east by convention.
    // If one is transmeridian and one is not, normalize toward the other.
    *aNormalization = !aIsTransmeridian  ? NORMALIZE_NONE
                      : bIsTransmeridian ? NORMALIZE_EAST
                      : aToBTrendsEast   ? NORMALIZE_EAST
                                         : NORMALIZE_WEST;
    *bNormalization = !bIsTransmeridian  ? NORMALIZE_NONE
                      : aIsTransmeridian ? NORMALIZE_EAST
                      : aToBTrendsEast   ? NORMALIZE_WEST
                                         : NORMALIZE_EAST;
}
