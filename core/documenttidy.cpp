// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (c) 2025-2026 Oliver Gardiner

// Connection tidy-up after editor edits: terminal attachment by exact
// contact, shared-stretch splitting and pass-through node merging. See
// DECISIONS.md "Document model and connectivity".

#include "document.h"

#include <QSet>

#include <algorithm>
#include <cmath>
#include <limits>

namespace {

bool nearZero(qreal value)
{
    return std::abs(value) <= kRouteGeometryEpsilon;
}

bool samePoint(QPointF a, QPointF b)
{
    return nearZero(a.x() - b.x()) && nearZero(a.y() - b.y());
}

// 0 right, 1 down, 2 left, 3 up (canvas coordinates); -1 if not axis-aligned.
int legDirection(QPointF from, QPointF to)
{
    const QPointF d = to - from;
    if (nearZero(d.y()) && !nearZero(d.x())) return d.x() > 0 ? 0 : 2;
    if (nearZero(d.x()) && !nearZero(d.y())) return d.y() > 0 ? 1 : 3;
    return -1;
}

QPointF unitVector(int direction)
{
    switch (direction) {
    case 0: return {1, 0};
    case 1: return {0, 1};
    case 2: return {-1, 0};
    default: return {0, -1};
    }
}

struct LegEnd
{
    int wire = -1;    // Index into m_wires.
    bool atStart = true;
};

QPointF legVertex(const WireRoute &route, bool atStart, int offset)
{
    return atStart ? route.vertices[offset] : route.vertices[route.vertices.size() - 1 - offset];
}

qreal firstSegmentLength(const WireRoute &route, bool atStart)
{
    const QPointF d = legVertex(route, atStart, 1) - legVertex(route, atStart, 0);
    return std::abs(d.x()) + std::abs(d.y());
}

// Move a leg's end vertex forward to point (which lies on its first segment)
// and drop the vertex it reaches.
void shortenLeg(WireRoute &route, bool atStart, QPointF point)
{
    auto &v = route.vertices;
    if (atStart) {
        v.first() = point;
        if (v.size() > 2 && samePoint(v[0], v[1])) v.removeFirst();
    } else {
        v.last() = point;
        if (v.size() > 2 && samePoint(v.last(), v[v.size() - 2])) v.removeLast();
    }
    v = compactRoute(v);
}

// Endpoint identities in first-appearance order with their incident leg ends,
// so every tidy step is deterministic.
QVector<std::pair<WireEndpoint, QVector<LegEnd>>> collectLegs(const QVector<WireRoute> &wires)
{
    QVector<std::pair<WireEndpoint, QVector<LegEnd>>> result;
    QHash<WireEndpoint, int> index;
    for (int i = 0; i < wires.size(); ++i) {
        for (const bool atStart : {true, false}) {
            const WireEndpoint &endpoint = atStart ? wires[i].start : wires[i].end;
            auto found = index.constFind(endpoint);
            if (found == index.cend()) {
                found = index.insert(endpoint, static_cast<int>(result.size()));
                result.append({endpoint, {}});
            }
            result[found.value()].second.append({i, atStart});
        }
    }
    return result;
}

} // namespace

Document::AttachResult Document::attachTerminal(ComponentId id, TerminalId terminalId,
                                                const QSet<WireId> &ignored)
{
    const Component *item = component(id);
    if (!item || terminalId < 0 || terminalId >= terminalCount(*item)) return AttachResult::Failed;
    const QPointF point = terminalPosition(*item, terminalId);
    const WireEndpoint terminal = makeTerminalEndpoint(id, terminalId);
    QVector<WireId> hits;
    std::optional<WireEndpoint> shared;
    bool ambiguous = false;
    for (const auto &route : m_wires) {
        // Routes already connected to this component before the edit are its
        // own wiring; one passing under the symbol body must not short it.
        if (ignored.contains(route.id)) continue;
        bool touches = false;
        for (int i = 0; i + 1 < route.vertices.size(); ++i) {
            if (pointOnRouteSegment(point, route.vertices[i], route.vertices[i + 1])) {
                touches = true;
                break;
            }
        }
        if (!touches) continue;
        std::optional<WireEndpoint> endpoint;
        if (samePoint(point, route.vertices.first())) endpoint = route.start;
        else if (samePoint(point, route.vertices.last())) endpoint = route.end;
        // Several legs are one site only when they already share the same
        // endpoint identity. Coordinate crossings remain separate.
        if (hits.isEmpty()) shared = endpoint;
        else if (!shared || !endpoint || *shared != *endpoint) ambiguous = true;
        hits.append(route.id);
    }
    if (hits.isEmpty()) return AttachResult::None;
    if (ambiguous) return AttachResult::Ambiguous;
    if (shared && isTerminal(*shared)) return AttachResult::Occupied;
    if (shared) {
        // Replace the bare node with the terminal identity. All its legs keep
        // their routes, IDs and electrical connectivity.
        const NodeId node = std::get<NodeId>(*shared);
        for (auto &route : m_wires) {
            if (route.start == *shared) { route.start = terminal; route.vertices.first() = point; }
            if (route.end == *shared) { route.end = terminal; route.vertices.last() = point; }
        }
        m_nodes.remove(node);
        return AttachResult::Connected;
    }
    QVector<QPointF> left, right;
    WireEndpoint start, end;
    if (!computeBranchSplit(hits.first(), point, &left, &right, &start, &end)
        || !idsAvailable(m_nextWireId, 2))
        return AttachResult::Failed;
    const WireId leftId = allocateWireId();
    const WireId rightId = allocateWireId();
    const auto it = std::find_if(m_wires.begin(), m_wires.end(),
        [&](const WireRoute &route) { return route.id == hits.first(); });
    const int index = static_cast<int>(std::distance(m_wires.begin(), it));
    m_wires.removeAt(index);
    m_wires.insert(index, WireRoute{rightId, right, terminal, end});
    m_wires.insert(index, WireRoute{leftId, left, start, terminal});
    return AttachResult::Connected;
}

bool Document::attachComponentTerminals(ComponentId id, QStringList *skipped)
{
    const Component *item = component(id);
    if (!item) return false;
    QSet<WireId> ignored;
    for (const auto &route : m_wires) {
        for (const auto *endpoint : {&route.start, &route.end})
            if (isTerminal(*endpoint) && std::get<TerminalRef>(*endpoint).component == id)
                ignored.insert(route.id);
    }
    const int count = terminalCount(*item);
    for (TerminalId t = 0; t < count; ++t) {
        const AttachResult result = attachTerminal(id, t, ignored);
        if (result == AttachResult::Failed) return false;
        if (skipped && (result == AttachResult::Ambiguous || result == AttachResult::Occupied)) {
            const auto *definition = symbol(component(id)->symbolId());
            skipped->append(QStringLiteral("Terminal %1 was left unconnected: %2.")
                .arg(definition->terminals[t].name,
                     result == AttachResult::Ambiguous
                         ? QStringLiteral("more than one wire connection touches it")
                         : QStringLiteral("the point is occupied by another component terminal")));
        }
    }
    return true;
}

void Document::renameEndpoint(const WireEndpoint &from, const WireEndpoint &to)
{
    if (from == to) return;
    for (auto &route : m_wires) {
        if (route.start == from) route.start = to;
        if (route.end == from) route.end = to;
    }
    if (isNode(from)) m_nodes.remove(std::get<NodeId>(from));
}

void Document::tidyConnections(QHash<WireId, WireId> *replaced)
{
    QVector<std::pair<WireEndpoint, int>> skippedSplits;
    QSet<NodeId> skippedMerges;
    // Every successful step removes overlap or a wire, so this bound is
    // only a guard against an unforeseen cycle.
    const int limit = 16 * (static_cast<int>(m_wires.size()) + static_cast<int>(m_nodes.size())) + 64;
    for (int step = 0; step < limit; ++step) {
        if (splitSharedLeg(&skippedSplits, replaced)) continue;
        if (mergeThroughNode(&skippedMerges, replaced)) continue;
        break;
    }
    removeOrphanNodes();
}

bool Document::splitSharedLeg(QVector<std::pair<WireEndpoint, int>> *skipped,
                              QHash<WireId, WireId> *replaced)
{
    const auto legs = collectLegs(m_wires);
    for (const auto &[endpoint, ends] : legs) {
        if (ends.size() < 2) continue;
        QPointF origin;
        if (!endpointPosition(endpoint, &origin)) continue;
        for (int direction = 0; direction < 4; ++direction) {
            if (skipped->contains({endpoint, direction})) continue;
            QVector<LegEnd> group;
            QSet<int> groupWires;
            bool repeated = false;
            for (const LegEnd &end : ends) {
                const WireRoute &route = m_wires[end.wire];
                if (legDirection(legVertex(route, end.atStart, 0), legVertex(route, end.atStart, 1)) != direction)
                    continue;
                repeated |= groupWires.contains(end.wire);
                groupWires.insert(end.wire);
                group.append(end);
            }
            if (group.size() < 2 || repeated) continue;

            qreal shared = std::numeric_limits<qreal>::max();
            for (const LegEnd &end : group)
                shared = std::min(shared, firstSegmentLength(m_wires[end.wire], end.atStart));
            const QPointF divergence = origin + unitVector(direction) * shared;

            // Legs that are nothing but the shared stretch end at an existing
            // identity at the divergence point.
            QVector<LegEnd> consumed, remaining;
            QVector<WireEndpoint> far;
            bool loop = false;
            for (const LegEnd &end : group) {
                const WireRoute &route = m_wires[end.wire];
                if (route.vertices.size() == 2
                    && nearZero(firstSegmentLength(route, end.atStart) - shared)) {
                    consumed.append(end);
                    const WireEndpoint other = end.atStart ? route.end : route.start;
                    loop |= other == endpoint;
                    if (!far.contains(other)) far.append(other);
                } else {
                    remaining.append(end);
                }
            }
            QVector<WireEndpoint> terminals;
            for (const auto &identity : far) if (isTerminal(identity)) terminals.append(identity);
            // Two distinct terminals at one point cannot become one identity.
            if (loop || terminals.size() > 1) {
                skipped->append({endpoint, direction});
                continue;
            }

            const auto savedWires = m_wires;
            const auto savedNodes = m_nodes;
            const auto savedNextNode = m_nextNodeId;
            const auto savedNextWire = m_nextWireId;
            const auto savedReplaced = replaced ? *replaced : QHash<WireId, WireId>{};
            QVector<WireId> removed;
            WireId survivor = kInvalidWireId;
            WireEndpoint target;

            const bool slide = isNode(endpoint) && group.size() == ends.size();
            if (slide) {
                // Every leg leaves this bare node the same way: the stretch
                // is retraced, so slide the node to where the legs separate.
                target = terminals.isEmpty() ? endpoint : terminals.first();
                for (const LegEnd &end : consumed) removed.append(m_wires[end.wire].id);
                if (!remaining.isEmpty()) survivor = m_wires[remaining.first().wire].id;
            } else if (far.isEmpty()) {
                if (!idsAvailable(m_nextNodeId, 1) || !idsAvailable(m_nextWireId, 1)) {
                    skipped->append({endpoint, direction});
                    continue;
                }
                const NodeId node = m_nextNodeId++;
                m_nodes.insert(node, divergence);
                target = makeNodeEndpoint(node);
            } else {
                target = terminals.isEmpty() ? far.first() : terminals.first();
                // Keep one consumed leg as the shared trunk; drop duplicates.
                for (const LegEnd &end : consumed) {
                    const WireRoute &route = m_wires[end.wire];
                    const WireEndpoint other = end.atStart ? route.end : route.start;
                    if (survivor == kInvalidWireId && other == target) survivor = route.id;
                }
                for (const LegEnd &end : consumed)
                    if (m_wires[end.wire].id != survivor) removed.append(m_wires[end.wire].id);
            }

            QVector<WireId> remainingIds;
            for (const LegEnd &end : remaining) {
                WireRoute &route = m_wires[end.wire];
                shortenLeg(route, end.atStart, divergence);
                (end.atStart ? route.start : route.end) = target;
                remainingIds.append(route.id);
            }
            if (!slide && far.isEmpty()) {
                const WireId trunk = allocateWireId();
                m_wires.append(WireRoute{trunk, {origin, divergence}, endpoint, target});
            }
            m_wires.erase(std::remove_if(m_wires.begin(), m_wires.end(), [&](const WireRoute &route) {
                return removed.contains(route.id);
            }), m_wires.end());
            if (replaced) {
                for (WireId id : removed)
                    if (survivor != kInvalidWireId) replaced->insert(id, survivor);
            }
            for (const auto &identity : far) renameEndpoint(identity, target);
            if (slide) renameEndpoint(endpoint, target);
            if (isNode(target)) m_nodes[std::get<NodeId>(target)] = divergence;

            bool valid = true;
            for (const auto &route : m_wires) {
                QPointF start, finish;
                if (!endpointPosition(route.start, &start) || !endpointPosition(route.end, &finish)
                    || !samePoint(start, route.vertices.first()) || !samePoint(finish, route.vertices.last())
                    || validateRouteGeometry(route.vertices) != RouteGeometryError::None) {
                    valid = false;
                    break;
                }
            }
            if (!valid) {
                m_wires = savedWires;
                m_nodes = savedNodes;
                m_nextNodeId = savedNextNode;
                m_nextWireId = savedNextWire;
                if (replaced) *replaced = savedReplaced;
                skipped->append({endpoint, direction});
                continue;
            }
            return true;
        }
    }
    return false;
}

bool Document::mergeThroughNode(QSet<NodeId> *skipped, QHash<WireId, WireId> *replaced)
{
    const auto legs = collectLegs(m_wires);
    for (const auto &[endpoint, ends] : legs) {
        if (!isNode(endpoint) || ends.size() != 2 || ends[0].wire == ends[1].wire) continue;
        const NodeId node = std::get<NodeId>(endpoint);
        if (skipped->contains(node)) continue;
        const int first = ends[0].wire, second = ends[1].wire;
        const int keep = m_wires[first].id < m_wires[second].id ? first : second;
        const int drop = keep == first ? second : first;
        const WireRoute survivor = m_wires[keep];
        WireRoute other = m_wires[drop];
        WireRoute merged{survivor.id, {}, {}, {}};
        if (survivor.end == endpoint) {
            // survivor ... -> node -> other ...
            if (other.start != endpoint) {
                std::reverse(other.vertices.begin(), other.vertices.end());
                std::swap(other.start, other.end);
            }
            merged.vertices = survivor.vertices + other.vertices.mid(1);
            merged.start = survivor.start;
            merged.end = other.end;
        } else {
            // other ... -> node -> survivor ...
            if (other.end != endpoint) {
                std::reverse(other.vertices.begin(), other.vertices.end());
                std::swap(other.start, other.end);
            }
            merged.vertices = other.vertices + survivor.vertices.mid(1);
            merged.start = other.start;
            merged.end = survivor.end;
        }
        merged.vertices = compactRoute(merged.vertices);
        if (validateRouteGeometry(merged.vertices) != RouteGeometryError::None) {
            skipped->insert(node);
            continue;
        }
        m_wires[keep] = merged;
        m_wires.removeAt(drop);
        m_nodes.remove(node);
        if (replaced) replaced->insert(other.id, survivor.id);
        return true;
    }
    return false;
}

WireId Document::survivingWire(const QHash<WireId, WireId> &replaced, WireId id) const
{
    for (int guard = 0; guard <= replaced.size() && !wire(id); ++guard) {
        const auto next = replaced.constFind(id);
        if (next == replaced.cend()) return kInvalidWireId;
        id = next.value();
    }
    return wire(id) ? id : kInvalidWireId;
}

QVector<WireId> Document::survivingWires(const QHash<WireId, WireId> &replaced,
                                         const QVector<WireId> &ids) const
{
    QVector<WireId> result;
    for (WireId id : ids) {
        const WireId current = survivingWire(replaced, id);
        if (current != kInvalidWireId && !result.contains(current)) result.append(current);
    }
    return result;
}
