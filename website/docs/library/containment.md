---
id: containment
title: Hierarchical containment
sidebar_label: Hierarchical containment
slug: /library/containment
---

H3 cells only *approximately* contain their children. This page explains what
that means and how to work with it.

## Logical and geographic containment

The H3 hierarchy is exact as a *logical* index: every cell has exactly one
parent at each coarser resolution, a cell always has the same children, and
[`cellToParent`](../api/hierarchy#celltoparent) of each child returns the cell.
[`compactCells`](../api/hierarchy#compactcells) and
[`uncompactCells`](../api/hierarchy#uncompactcells) rely on this, so
uncompacting a compacted set gives back the original cells.

It is not exact *geographically*: a hexagon cannot be split exactly into
seven smaller hexagons. The seven children of a cell cover most of it, but
parts of the outer children lie outside the parent, and parts of the parent
are covered by children of its neighbors.

<div align="center">
  <img src="/images/parent-child.png" style={{width:'400px'}} /><br />
  <i>A parent hexagon approximately contains seven children</i>
</div>

The cell borders at a single resolution are not affected: indexing points,
finding neighbors or measuring distances at one resolution is exact.

## A point can be outside the parent of its cell

Because of this, for a point `p` and resolution `res`,
`cellToParent(latLngToCell(p, res), res - 1)` is not always the same cell as
`latLngToCell(p, res - 1)`.

For uniformly random points this happens for about 7% of the points when
going up one resolution, at every resolution. Going up from resolution 15 to
any coarser resolution, it happens for about 6.5% of the points. These
values were measured with [h3-py](https://github.com/uber/h3-py) on 200,000
random points.

The same applies to areas: the union of the descendants of a cell does not
have the same shape as the cell.

## Recommendations

* Use one way of reaching coarser resolutions for a dataset. Either index the
  points at each resolution with [`latLngToCell`](../api/indexing#latlngtocell),
  or index them at the finest resolution and use `cellToParent`. Mixing both
  gives different cells for points near the cell borders.
* To aggregate data indexed at a fine resolution, use `cellToParent`: each
  fine cell is counted in exactly one coarser cell.
* When exact boundaries matter, use H3 as a fast first filter and confirm the
  result with a point-in-polygon test on the original geometry.

## Links

* [Indexing highlights](../highlights/indexing)
* [Hierarchical grid functions](../api/hierarchy)
* Observable notebook example: [H3 Hierarchical (Non)Containment](https://observablehq.com/@nrabinowitz/h3-hierarchical-non-containment?collection=@nrabinowitz/h3)
