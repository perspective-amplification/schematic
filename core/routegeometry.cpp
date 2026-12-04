#include "routegeometry.h"

#include <algorithm>
#include <cmath>

RouteGeometryError validateRouteGeometry(const QVector<QPointF> &vertices)
{
    if (vertices.size() < 2)
        return RouteGeometryError::TooFewVertices;

    for (const QPointF &point : vertices) {
        if (!std::isfinite(point.x()) || !std::isfinite(point.y()))
            return RouteGeometryError::NonFiniteCoordinate;
    }

    for (int i = 1; i < vertices.size(); ++i) {
        const qreal dx = std::abs(vertices[i].x() - vertices[i - 1].x());
        const qreal dy = std::abs(vertices[i].y() - vertices[i - 1].y());
        if (dx <= kRouteGeometryEpsilon && dy <= kRouteGeometryEpsilon)
            return RouteGeometryError::ZeroLengthSegment;
        if (dx > kRouteGeometryEpsilon && dy > kRouteGeometryEpsilon)
            return RouteGeometryError::DiagonalSegment;

        // The previous segment was already checked to be non-zero and
        // axis-aligned, so a reversal is a same-axis pair with opposite signs.
        if (i >= 2) {
            const qreal prevDx = vertices[i - 1].x() - vertices[i - 2].x();
            const qreal prevDy = vertices[i - 1].y() - vertices[i - 2].y();
            const qreal curDx = vertices[i].x() - vertices[i - 1].x();
            const qreal curDy = vertices[i].y() - vertices[i - 1].y();
            const bool bothHorizontal = std::abs(prevDy) <= kRouteGeometryEpsilon
                && std::abs(curDy) <= kRouteGeometryEpsilon;
            const bool bothVertical = std::abs(prevDx) <= kRouteGeometryEpsilon
                && std::abs(curDx) <= kRouteGeometryEpsilon;
            if ((bothHorizontal && prevDx * curDx < 0.0)
                || (bothVertical && prevDy * curDy < 0.0))
                return RouteGeometryError::CollinearBacktrack;
        }
    }

    return RouteGeometryError::None;
}

namespace {

bool nearValue(qreal a, qreal b)
{
    return std::abs(a - b) <= kRouteGeometryEpsilon;
}

} // namespace

bool pointOnRouteSegment(const QPointF &p, const QPointF &a, const QPointF &b)
{
    if (nearValue(a.x(), b.x()))
        return nearValue(p.x(), a.x()) && p.y() >= std::min(a.y(), b.y()) - kRouteGeometryEpsilon
            && p.y() <= std::max(a.y(), b.y()) + kRouteGeometryEpsilon;
    if (nearValue(a.y(), b.y()))
        return nearValue(p.y(), a.y()) && p.x() >= std::min(a.x(), b.x()) - kRouteGeometryEpsilon
            && p.x() <= std::max(a.x(), b.x()) + kRouteGeometryEpsilon;
    return false;
}

QVector<QPointF> compactRoute(const QVector<QPointF> &points)
{
    QVector<QPointF> cleaned;
    for (const QPointF &point : points) {
        if (!cleaned.isEmpty() && nearValue(cleaned.last().x(), point.x())
            && nearValue(cleaned.last().y(), point.y()))
            continue;
        while (cleaned.size() >= 2) {
            const QPointF u = cleaned.last() - cleaned[cleaned.size() - 2];
            const QPointF v = point - cleaned.last();
            const bool collinear = (nearValue(u.x(), 0) && nearValue(v.x(), 0))
                                || (nearValue(u.y(), 0) && nearValue(v.y(), 0));
            if (!collinear || QPointF::dotProduct(u, v) <= 0) break;
            cleaned.removeLast();
        }
        cleaned.append(point);
    }
    return cleaned;
}
