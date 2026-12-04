#ifndef ROUTEGEOMETRY_H
#define ROUTEGEOMETRY_H

#include <QPointF>
#include <QVector>

enum class RouteGeometryError
{
    None,
    TooFewVertices,
    NonFiniteCoordinate,
    ZeroLengthSegment,
    DiagonalSegment,
    // Two consecutive segments on the same axis that run in opposite
    // directions, e.g. (0,0) -> (50,0) -> (30,0). Collinear segments that
    // keep going the same way are still accepted.
    CollinearBacktrack,
};

constexpr qreal kRouteGeometryEpsilon = 1e-9;

RouteGeometryError validateRouteGeometry(const QVector<QPointF> &vertices);

// True if point lies on the closed axis-aligned segment a-b (within epsilon).
bool pointOnRouteSegment(const QPointF &point, const QPointF &a, const QPointF &b);
// Remove duplicate vertices and merge consecutive same-direction collinear
// segments. Reversals are kept so validateRouteGeometry() still rejects them.
QVector<QPointF> compactRoute(const QVector<QPointF> &points);

#endif // ROUTEGEOMETRY_H
