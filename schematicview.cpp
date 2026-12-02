#include "schematicview.h"
#include "symbolmimedata.h"

#include <QContextMenuEvent>
#include <QCursor>
#include <QDragEnterEvent>
#include <QDragMoveEvent>
#include <QDropEvent>
#include <QMouseEvent>
#include <QApplication>
#include <QKeyEvent>
#include <QWheelEvent>
#include <QPainter>
#include <QScrollBar>
#include <QtMath>
#include <cmath>

SchematicView::SchematicView(QWidget *parent)
    : QGraphicsView(parent)
{
    setRenderHint(QPainter::Antialiasing, true);
    setRenderHint(QPainter::TextAntialiasing, true);
    setRenderHint(QPainter::SmoothPixmapTransform, true);
    setViewportUpdateMode(QGraphicsView::FullViewportUpdate);
    setDragMode(QGraphicsView::NoDrag);
    setTransformationAnchor(QGraphicsView::AnchorUnderMouse);
    setResizeAnchor(QGraphicsView::AnchorViewCenter);
    setMouseTracking(true);
    setBackgroundBrush(Qt::white);
    // QAbstractScrollArea (QGraphicsView's base) defaults to Qt::NoFocus, so
    // without this a canvas click never gives the view keyboard focus and
    // Escape/Delete (handled by SchematicScene::keyPressEvent(), which only
    // ever receives events the view forwards) would silently do nothing.
    setFocusPolicy(Qt::StrongFocus);
    setAcceptDrops(true);
    viewport()->setAcceptDrops(true);
}

QPointF SchematicView::pastePosition() const
{
    return mapToScene(m_pastePointerPosition.value_or(viewport()->rect().center()));
}

void SchematicView::setScene(QGraphicsScene *newScene)
{
    endPan();
    cancelSelectionBox();
    disconnect(m_boxResetConnection);
    QGraphicsView::setScene(newScene);
    setSceneRect(QRectF());
    if (auto *schematic = qobject_cast<SchematicScene *>(newScene))
        m_boxResetConnection = connect(schematic, &SchematicScene::selectionGestureReset,
                                      this, &SchematicView::cancelSelectionBox);
}

void SchematicView::cancelSelectionBox()
{
    const bool pending = m_boxPending;
    m_boxPending = m_boxActive = false;
    if (pending) {
        if (auto *schematic = qobject_cast<SchematicScene *>(scene()))
            schematic->restoreSelection(m_boxInitialSelection);
        viewport()->update();
    }
}

void SchematicView::updateSelectionBox(QPoint position)
{
    m_boxEnd = position;
    if (!m_boxActive && (position - m_boxStart).manhattanLength()
                           < QApplication::startDragDistance())
        return;
    m_boxActive = true;
    if (auto *schematic = qobject_cast<SchematicScene *>(scene()))
        schematic->selectInBox(QRectF(mapToScene(m_boxStart), mapToScene(m_boxEnd)).normalized(),
                               m_boxEnd.x() < m_boxStart.x(),
                               m_boxAdditive ? m_boxInitialSelection : SchematicScene::Selection{});
    viewport()->update();
}

void SchematicView::keyPressEvent(QKeyEvent *event)
{
    if (m_panButton != Qt::NoButton && event->key() == Qt::Key_Escape) {
        endPan();
        event->accept();
        return;
    }
    if (m_boxPending && event->key() == Qt::Key_Escape) {
        cancelSelectionBox();
        event->accept();
        return;
    }
    if (m_boxPending)
        cancelSelectionBox();
    QGraphicsView::keyPressEvent(event);
}

void SchematicView::focusOutEvent(QFocusEvent *event)
{
    endPan();
    cancelSelectionBox();
    if (auto *schematic = qobject_cast<SchematicScene *>(scene())) schematic->cancelMove();
    QGraphicsView::focusOutEvent(event);
}

void SchematicView::paintEvent(QPaintEvent *event)
{
    QGraphicsView::paintEvent(event);
    if (!m_boxActive)
        return;
    QPainter painter(viewport());
    const bool crossing = m_boxEnd.x() < m_boxStart.x();
    const QColor color = crossing ? QColor(0, 135, 65) : QColor(35, 95, 210);
    painter.setPen(QPen(color, 1, crossing ? Qt::DashLine : Qt::SolidLine));
    QColor fill = color;
    fill.setAlpha(30);
    painter.setBrush(fill);
    painter.drawRect(QRect(m_boxStart, m_boxEnd).normalized());
}

void SchematicView::dragEnterEvent(QDragEnterEvent *event)
{
    if (SymbolMimeData::read(event->mimeData())) {
        event->setDropAction(Qt::CopyAction);
        event->accept();
        return;
    }
    event->ignore();
}

void SchematicView::dragMoveEvent(QDragMoveEvent *event)
{
    if (SymbolMimeData::read(event->mimeData())) {
        event->setDropAction(Qt::CopyAction);
        event->accept();
        return;
    }
    event->ignore();
}

void SchematicView::dropEvent(QDropEvent *event)
{
    const std::optional<SymbolId> id = SymbolMimeData::read(event->mimeData());
    if (!id) {
        event->ignore();
        return;
    }

    const QPoint viewportPosition = event->position().toPoint();
    emit symbolDropped(*id, mapToScene(viewportPosition));
    setFocus(Qt::MouseFocusReason);
    event->setDropAction(Qt::CopyAction);
    event->accept();
}

void SchematicView::applyZoom(qreal factor, std::optional<QPointF> viewportPosition)
{
    const qreal newZoom = qBound(kMinZoom, m_zoomFactor * factor, kMaxZoom);
    if (qFuzzyCompare(newZoom, m_zoomFactor))
        return;

    const qreal effectiveFactor = newZoom / m_zoomFactor;
    const QPoint cursor = viewport()->mapFromGlobal(QCursor::pos());
    const QPointF anchor = viewportPosition.value_or(
        viewport()->rect().contains(cursor) ? cursor : viewport()->rect().center());
    const QPointF sceneAnchor = viewportTransform().inverted().map(anchor);
    const auto previousAnchor = transformationAnchor();
    setTransformationAnchor(QGraphicsView::NoAnchor);
    scale(effectiveFactor, effectiveFactor);
    setTransformationAnchor(previousAnchor);
    positionScenePoint(sceneAnchor, anchor);
    m_zoomFactor = newZoom;
    emit zoomFactorChanged(m_zoomFactor);
}

void SchematicView::positionScenePoint(QPointF scenePoint, QPointF viewportPoint)
{
    const auto inverse = viewportTransform().inverted();
    const QRectF viewportBounds{QPointF(), QSizeF(maximumViewportSize())};
    QRectF required = inverse.mapRect(viewportBounds.adjusted(-2, -2, 2, 2));
    required.translate(scenePoint - inverse.map(viewportPoint));
    // A fixed scene rectangle clamps the scrollbars at the edges and centres
    // the canvas when zoomed far out. Grow only this view's navigation area.
    if (!sceneRect().contains(required))
        setSceneRect(sceneRect().united(required));

    const QPointF offset = viewportTransform().map(scenePoint) - viewportPoint;
    horizontalScrollBar()->setValue(horizontalScrollBar()->value() + qRound(offset.x()));
    verticalScrollBar()->setValue(verticalScrollBar()->value() + qRound(offset.y()));
}

void SchematicView::endPan()
{
    if (m_panButton == Qt::NoButton) return;
    m_panButton = Qt::NoButton;
    viewport()->unsetCursor();
}

void SchematicView::zoomIn()
{
    applyZoom(kZoomStep);
}

void SchematicView::zoomOut()
{
    applyZoom(1.0 / kZoomStep);
}

void SchematicView::zoomReset()
{
    applyZoom(1.0 / m_zoomFactor);
}

void SchematicView::zoomToFit()
{
    if (!scene())
        return;

    const QRectF target = scene()->itemsBoundingRect();
    if (target.isEmpty())
        return;

    fitInView(target, Qt::KeepAspectRatio);
    m_zoomFactor = transform().m11();
    emit zoomFactorChanged(m_zoomFactor);
}

void SchematicView::wheelEvent(QWheelEvent *event)
{
    m_pastePointerPosition = event->position().toPoint();
    const bool control = event->modifiers().testFlag(Qt::ControlModifier);
    if (m_cadStyleMouseWheel != control) {
        if (event->angleDelta().y() > 0)
            applyZoom(kZoomStep, event->position());
        else if (event->angleDelta().y() < 0)
            applyZoom(1.0 / kZoomStep, event->position());
        event->accept();
        return;
    }

    // Remove Ctrl so scrolling uses the ordinary vertical scroll increment
    // rather than the scrollbar's Ctrl+wheel page-step acceleration.
    const auto modifiers = event->modifiers();
    event->setModifiers(modifiers & ~Qt::ControlModifier);
    QGraphicsView::wheelEvent(event);
    event->setModifiers(modifiers);
}

void SchematicView::mouseMoveEvent(QMouseEvent *event)
{
    m_pastePointerPosition = event->pos();
    if (m_panButton != Qt::NoButton) {
        positionScenePoint(m_panAnchor, event->position());
        emit mouseScenePositionChanged(mapToScene(event->pos()));
        event->accept();
        return;
    }
    emit mouseScenePositionChanged(mapToScene(event->pos()));
    if (m_boxPending) {
        updateSelectionBox(event->pos());
        event->accept();
        return;
    }
    QGraphicsView::mouseMoveEvent(event);
}

void SchematicView::mousePressEvent(QMouseEvent *event)
{
    m_pastePointerPosition = event->pos();
    if (m_panButton != Qt::NoButton) {
        event->accept();
        return;
    }
    m_suppressMouseContextMenu = false;
    auto *schematic = qobject_cast<SchematicScene *>(scene());
    const QPointF scenePoint = viewportTransform().inverted().map(event->position());
    const bool rightPan = event->button() == Qt::RightButton && schematic
        && !schematic->moveInProgress() && schematic->canStartSelectionBox(scenePoint);
    if (event->button() == Qt::MiddleButton || rightPan) {
        cancelSelectionBox();
        if (schematic) schematic->cancelMove();
        m_panAnchor = scenePoint;
        m_panButton = event->button();
        m_suppressMouseContextMenu = rightPan;
        viewport()->setCursor(Qt::ClosedHandCursor);
        event->accept();
        return;
    }
    if (event->button() == Qt::LeftButton) {
        if (auto *schematic = qobject_cast<SchematicScene *>(scene())) {
            if (schematic->canStartSelectionBox(mapToScene(event->pos()))) {
                emit schematic->selectionInteractionStarted();
                setFocus(Qt::MouseFocusReason);
                m_boxInitialSelection = schematic->selection();
                m_boxStart = m_boxEnd = event->pos();
                m_boxAdditive = event->modifiers().testFlag(Qt::ControlModifier);
                m_boxPending = true;
                event->accept();
                return;
            }
        }
    }
    QGraphicsView::mousePressEvent(event);
}

void SchematicView::mouseReleaseEvent(QMouseEvent *event)
{
    if (m_boxPending && event->button() == Qt::LeftButton) {
        updateSelectionBox(event->pos());
        if (!m_boxActive && !m_boxAdditive)
            static_cast<SchematicScene *>(scene())->restoreSelection({});
        m_boxPending = m_boxActive = false;
        viewport()->update();
        event->accept();
        return;
    }
    if (m_panButton != Qt::NoButton) {
        if (event->button() == m_panButton) endPan();
        event->accept();
        return;
    }
    QGraphicsView::mouseReleaseEvent(event);
}

void SchematicView::contextMenuEvent(QContextMenuEvent *event)
{
    if (m_suppressMouseContextMenu && event->reason() == QContextMenuEvent::Mouse) {
        event->accept();
        return;
    }
    QGraphicsView::contextMenuEvent(event);
}

void SchematicView::setGridSpacing(qreal spacing)
{
    if (!std::isfinite(spacing) || spacing <= 0.0)
        return;
    if (qFuzzyCompare(spacing, m_gridSpacingMinor))
        return;
    m_gridSpacingMinor = spacing;
    viewport()->update();
}

void SchematicView::drawBackground(QPainter *painter, const QRectF &rect)
{
    QGraphicsView::drawBackground(painter, rect);

    const qreal minor = m_gridSpacingMinor;
    const qreal major = minor * kMajorGridRatio;
    const qreal left = qFloor(rect.left() / minor) * minor;
    const qreal top  = qFloor(rect.top()  / minor) * minor;

    QVarLengthArray<QLineF, 256> minorLines;
    QVarLengthArray<QLineF, 64>  majorLines;

    for (qreal x = left; x < rect.right(); x += minor) {
        if (std::abs(std::fmod(x, major)) < minor * 0.05)
            majorLines.append(QLineF(x, rect.top(), x, rect.bottom()));
        else
            minorLines.append(QLineF(x, rect.top(), x, rect.bottom()));
    }
    for (qreal y = top; y < rect.bottom(); y += minor) {
        if (std::abs(std::fmod(y, major)) < minor * 0.05)
            majorLines.append(QLineF(rect.left(), y, rect.right(), y));
        else
            minorLines.append(QLineF(rect.left(), y, rect.right(), y));
    }

    painter->setPen(QPen(QColor(230, 230, 230), 0));
    painter->drawLines(minorLines.data(), minorLines.size());

    painter->setPen(QPen(QColor(200, 200, 200), 0));
    painter->drawLines(majorLines.data(), majorLines.size());
}
