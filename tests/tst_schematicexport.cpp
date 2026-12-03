#include "../schematicsvgexporter.h"
#include "../symbolrenderer.h"
#include "../schematicfont.h"
#include "../svgfontembedder.h"
#include "../commandlineexport.h"
#include <QFontDatabase>
#include <QtEndian>
#include <QSettings>
#include <QScopeGuard>
#include "../schematicscene.h"
#include "../schematicitems.h"
#include "document.h"
#include "documentloadresult.h"

#include <QFile>
#include <QGraphicsSceneMouseEvent>
#include <QImage>
#include <QPainter>
#include <QSvgRenderer>
#include <QTemporaryDir>
#include <QXmlStreamReader>
#include <QTextBlock>
#include <QProcess>
#include <QtTest>

class ExportScene : public SchematicScene
{
public:
    void press(QPointF point) {
        QGraphicsSceneMouseEvent event(QEvent::GraphicsSceneMousePress);
        event.setScenePos(point); event.setButton(Qt::LeftButton); event.setButtons(Qt::LeftButton);
        mousePressEvent(&event);
    }
};

class SchematicExportTests : public QObject
{
    Q_OBJECT
private slots:
    void functionBlocksKeepTheirNamesUpright();
    void globalFontsReachSvgAndNoteLayout();
    void fontEmbeddingPermissions();
    void sfntAssemblyChecksums();
    void svgFontEmbeddingFollowsPreference();
    void exportUsesDrawingStyleFonts();
    void commandLineExport();
    void consoleProgramExports();
    void drawingOptionsExportAndReview();
    void handDrawnExportMatchesSceneAndTopology();
    void noteAppearanceExport();
    void wrappedNotesExportWithoutFrames();
    void vectorLabelsFillsAndWhiteBackground();
    void tightBoundsAndTransforms();
    void fractionalBoundsFillCenteredViewport();
    void labelsDoNotExtendExportToCanvasOrigin();
    void powerManagementLeadTipsRender();
    void potentiometerArtworkTracksTerminals();
    void liveEditingStateIsExcluded();
    void fileFailuresPreserveExistingOutput();
};

void SchematicExportTests::functionBlocksKeepTheirNamesUpright()
{
    const auto check = [](const SymbolId &kind, qreal terminalOffset, const QString &defaultName = QStringLiteral("Function")) {
        Document doc;
        const QPointF position(100, 100);
        const auto id = doc.addComponent(kind, position);
        QVERIFY(id);
        const auto *symbol = doc.symbol(kind);
        QVERIFY(symbol);
        QVERIFY(symbol->centeredValue);
        QCOMPARE(symbol->terminals.size(), 2);
        QCOMPARE(symbol->terminals[0].name, QString("in"));
        QCOMPARE(symbol->terminals[1].name, QString("out"));
        QCOMPARE(doc.component(id)->value(), defaultName);
        QVERIFY(!doc.component(id)->property("reference")->visible);
        QCOMPARE(doc.component(id)->terminalPosition(0, *symbol), position - QPointF(terminalOffset, 0));
        QCOMPARE(doc.component(id)->terminalPosition(1, *symbol), position + QPointF(terminalOffset, 0));
        QVERIFY(doc.setComponentLabels(id, doc.component(id)->reference(), "Tone control"));
        QCOMPARE(doc.toJson().value("formatVersion").toInt(), 15);
        QVERIFY(doc.setValueFontSize(id, 6));
        QVERIFY(doc.rotateComponent(id, Rotation::Deg90));
        QCOMPARE(doc.component(id)->terminalPosition(1, *symbol), position + QPointF(0, terminalOffset));
        QVERIFY(doc.setComponentMirrored(id, true));

        auto loaded = Document::fromJsonBytes(doc.toJsonBytes());
        QVERIFY(loaded.document);
        QCOMPARE(loaded.document->component(id)->valueFontSize(), 6);
        SchematicScene scene;
        scene.bindDocument(&*loaded.document);
        int labels = 0;
        for (auto *item : scene.items()) {
            const auto *label = qgraphicsitem_cast<ComponentLabelItem *>(item);
            if (!label) continue;
            ++labels;
            QCOMPARE(label->text(), QString("Tone control"));
            QCOMPARE(label->font().pixelSize(), 6);
            QCOMPARE(label->sceneBoundingRect().center(), position);
            QCOMPARE(label->sceneTransform().m11(), 1.0);
            QCOMPARE(label->sceneTransform().m12(), 0.0);
        }
        QCOMPARE(labels, 1);
        QVERIFY(SchematicSvgExporter::render(*loaded.document).contains("Tone control"));

        QVector<ComponentId> pasted;
        QVERIFY(doc.pasteFragment(doc.copyFragment({id}, {}), {100, 0}, &pasted, nullptr, nullptr));
        QCOMPARE(pasted.size(), 1);
        QCOMPARE(doc.component(pasted.first())->value(), QString("Tone control"));
        QCOMPARE(doc.component(pasted.first())->valueFontSize(), 6);
    };
    check(SymbolId("Block.Function"), 30);
    check(SymbolId("Block.WideFunction"), 50);
    check(SymbolId("Block.DirectionalFunction"), 30, QStringLiteral("Function"));
    check(SymbolId("Block.GenericFunction"), 30, QStringLiteral("f(v)"));
    check(SymbolId("Block.InverseFunction"), 30, QStringLiteral("f\u207b\u00b9(v)"));
}

void SchematicExportTests::noteAppearanceExport()
{
    Document doc; const auto id=doc.addNote({},"Short\nSecond",120);
    QVERIFY(doc.setNoteAppearance(id,PropertyJustification::Right,"#ffe080","#204080"));
    NoteItem item(*doc.note(id));
    QCOMPARE(item.document()->firstBlock().blockFormat().alignment(),Qt::Alignment(Qt::AlignRight));
    QCOMPARE(item.document()->lastBlock().blockFormat().alignment(),Qt::Alignment(Qt::AlignRight));
    const auto bytes=SchematicSvgExporter::render(doc);
    QSvgRenderer renderer(bytes); QVERIFY(renderer.isValid());
    QImage image(renderer.defaultSize()*4,QImage::Format_ARGB32_Premultiplied); image.fill(Qt::transparent);
    { QPainter painter(&image); renderer.render(&painter); }
    int fill=0,outline=0;
    for(int y=0;y<image.height();++y) for(int x=0;x<image.width();++x) {
        const auto colour=image.pixelColor(x,y);
        if(colour==QColor("#ffe080")) ++fill;
        if(colour==QColor("#204080")) ++outline;
    }
    QVERIFY(fill>100); QVERIFY(outline>50);
    QVERIFY(image.save(QCoreApplication::applicationDirPath()+"/styled-note-export.png"));
}

void SchematicExportTests::wrappedNotesExportWithoutFrames()
{
    Document doc;
    const QString text = "A wrapped note with several words.\n\nSecond <plain> paragraph & punctuation.";
    const auto note = doc.addNote({10,-20},text,160);
    QVERIFY(note);
    const auto wide = SchematicSvgExporter::render(doc);
    QSvgRenderer wideRenderer(wide); QVERIFY(wideRenderer.isValid());
    QVERIFY(doc.setNote(note,{10,-20},text,80));
    const auto narrow = SchematicSvgExporter::render(doc);
    QSvgRenderer renderer(narrow); QVERIFY(renderer.isValid());
    QVERIFY(renderer.viewBoxF().height() > wideRenderer.viewBoxF().height());
    QVERIFY(renderer.viewBoxF().width() < wideRenderer.viewBoxF().width());
    QXmlStreamReader xml(narrow);
    QString labels; int images = 0;
    while (!xml.atEnd()) {
        xml.readNext(); if (!xml.isStartElement()) continue;
        if (xml.name() == QStringLiteral("image")) ++images;
        for (const auto &attribute : xml.attributes())
            if (attribute.name() == QStringLiteral("stroke"))
                QVERIFY(attribute.value() == QStringLiteral("none") || QColor(attribute.value().toString()) == Qt::black);
        if (xml.name() == QStringLiteral("text")) labels += xml.readElementText(QXmlStreamReader::IncludeChildElements) + ' ';
    }
    QVERIFY(!xml.hasError()); QCOMPARE(images,0);
    QVERIFY(labels.contains("Second")); QVERIFY(labels.contains("<plain>")); QVERIFY(labels.contains("punctuation."));
    QImage image(renderer.defaultSize()*4,QImage::Format_ARGB32_Premultiplied); image.fill(Qt::white);
    { QPainter painter(&image); renderer.render(&painter); }
    QVERIFY(image.save(QCoreApplication::applicationDirPath()+"/wrapped-note-export.png"));
}

void SchematicExportTests::vectorLabelsFillsAndWhiteBackground()
{
    Document doc;
    const auto a = doc.addComponent(SymbolIds::Resistor, {});
    const auto b = doc.addComponent(SymbolIds::Resistor, {100,0});
    QVERIFY(doc.addWire(makeTerminalEndpoint(a,1), {}, makeTerminalEndpoint(b,0)));
    const auto rail = doc.placeComponent(SymbolIds::RailVCC, {50,-20});
    QVERIFY(rail != kInvalidComponentId);
    QVERIFY(doc.setComponentLabels(a, "R1", "10k & <test>"));
    QVERIFY(doc.setComponentLabels(b, "R2", "hidden-value"));
    QVERIFY(doc.editProperties({b}, {{PropertyEdit::Kind::SetVisible,"value",{},{},false}}));
    const auto before = doc.toJsonBytes();
    QString error;
    const auto bytes = SchematicSvgExporter::render(doc, &error);
    QVERIFY2(!bytes.isEmpty(), qPrintable(error));
    QCOMPARE(doc.toJsonBytes(), before);
    QXmlStreamReader xml(bytes);
    QString labels;
    int paths = 0, images = 0, dots = 0;
    while (!xml.atEnd()) {
        xml.readNext();
        if (!xml.isStartElement()) continue;
        if (xml.name() == QStringLiteral("image")) ++images;
        if (xml.name() == QStringLiteral("path")) ++paths;
        if (xml.name() == QStringLiteral("ellipse")
            && xml.attributes().value("rx").toDouble() == 2.5
            && xml.attributes().value("ry").toDouble() == 2.5) ++dots;
        if (xml.name() == QStringLiteral("circle")
            && xml.attributes().value("r").toDouble() == 2.5) ++dots;
        for (const auto &attribute : xml.attributes()) {
            if (attribute.name() == QStringLiteral("fill") || attribute.name() == QStringLiteral("stroke")) {
                const auto value = attribute.value().toString();
                if (value == "none") continue;
                const QColor colour(value);
                QVERIFY2(colour == Qt::black || colour == Qt::white, qPrintable(value));
            }
        }
        if (xml.name() == QStringLiteral("text")) labels += xml.readElementText(QXmlStreamReader::IncludeChildElements);
    }
    QVERIFY2(!xml.hasError(), qPrintable(xml.errorString()));
    QVERIFY(paths > 0);
    QCOMPARE(images, 0);
    QCOMPARE(dots, 1);
    QVERIFY(labels.contains("R1"));
    QVERIFY(labels.contains("Vcc"));
    QVERIFY(labels.contains("10k & <test>"));
    QVERIFY(!labels.contains("hidden-value"));
    QSvgRenderer renderer(bytes);
    QVERIFY(renderer.isValid());
    QVERIFY(renderer.viewBoxF().width() < 400);
    QVERIFY(renderer.viewBoxF().height() < 200);
    QImage image(renderer.defaultSize() * 4, QImage::Format_ARGB32_Premultiplied);
    image.fill(Qt::transparent);
    { QPainter painter(&image); renderer.render(&painter); }
    QCOMPARE(image.pixelColor(0,0), QColor(Qt::white));
    int black = 0, white = 0;
    for (int y = 0; y < image.height(); ++y)
        for (int x = 0; x < image.width(); ++x) {
            const QColor pixel = image.pixelColor(x,y);
            QCOMPARE(pixel.alpha(), 255);
            if (pixel == Qt::black) ++black;
            if (pixel == Qt::white) ++white;
        }
    QVERIFY(black > 20); QVERIFY(white > 20);
    QVERIFY(image.save(QCoreApplication::applicationDirPath() + "/svg-export-preview.png"));
    image.fill(Qt::white);
    { QPainter painter(&image); renderer.render(&painter); }
    QVERIFY(image.save(QCoreApplication::applicationDirPath() + "/svg-export-preview-white.png"));
    QVERIFY(SchematicSvgExporter::write(doc, QCoreApplication::applicationDirPath() + "/svg-export-preview.svg", &error));
}

void SchematicExportTests::fractionalBoundsFillCenteredViewport()
{
    Document doc;
    const auto first = doc.addComponent(SymbolIds::Resistor, {701.25, -499.75});
    const auto second = doc.addComponent(SymbolIds::Resistor, {751.75, -499.75});
    QVERIFY(doc.editProperties({first, second}, {{PropertyEdit::Kind::SetVisible, "reference", {}, {}, false}}));
    QSvgRenderer renderer(SchematicSvgExporter::render(doc));
    QVERIFY(renderer.isValid());
    QCOMPARE(renderer.defaultSize(), QSize(112, 31));
    QCOMPARE(renderer.viewBoxF(), QRectF(0, 0, 112, 31));

    QImage image(renderer.defaultSize() * 8, QImage::Format_ARGB32_Premultiplied);
    image.fill(Qt::transparent);
    { QPainter painter(&image); renderer.render(&painter); }
    QCOMPARE(image.pixelColor(0, 0), QColor(Qt::white));
    QCOMPARE(image.pixelColor(image.width() - 1, image.height() - 1), QColor(Qt::white));
    const int y = image.height() / 2;
    int left = 0;
    while (left < image.width() && image.pixelColor(left, y) == QColor(Qt::white)) ++left;
    int right = image.width() - 1;
    while (right >= 0 && image.pixelColor(right, y) == QColor(Qt::white)) --right;
    QVERIFY(left < right);
    QCOMPARE(left, image.width() - 1 - right);
}

void SchematicExportTests::labelsDoNotExtendExportToCanvasOrigin()
{
    Document doc;
    const auto id = doc.addComponent(SymbolIds::Resistor, {});
    QVERIFY(doc.setComponentLabels(id, QStringLiteral("R1"), QStringLiteral("22k")));
    QSvgRenderer original(SchematicSvgExporter::render(doc));
    QVERIFY(original.isValid());
    QVERIFY(original.defaultSize().width() < 100);

    for (const QPointF position : {QPointF(-425, -250), QPointF(700, 500)}) {
        QVERIFY(doc.moveComponent(id, position));
        SchematicScene scene;
        scene.bindDocument(&doc);
        int blocks = 0;
        for (const auto *item : scene.items()) {
            if (item->type() != PropertyBlockItem::Type) continue;
            ++blocks;
            QRectF rows;
            for (const auto *child : item->childItems())
                rows = rows.united(child->sceneBoundingRect());
            QCOMPARE(item->sceneBoundingRect(), rows);
        }
        QCOMPARE(blocks, 1);
        QSvgRenderer moved(SchematicSvgExporter::render(doc));
        QVERIFY(moved.isValid());
        QCOMPARE(moved.viewBoxF(), original.viewBoxF());
        QCOMPARE(moved.defaultSize(), original.defaultSize());

        QImage expected(original.defaultSize() * 4, QImage::Format_ARGB32_Premultiplied);
        expected.fill(Qt::transparent);
        QImage actual = expected;
        { QPainter painter(&expected); original.render(&painter); }
        { QPainter painter(&actual); moved.render(&painter); }
        QCOMPARE(actual, expected);
    }
}

void SchematicExportTests::tightBoundsAndTransforms()
{
    Document doc;
    const auto a = doc.addComponent(SymbolIds::Resistor, {});
    const auto b = doc.addComponent(SymbolIds::Resistor, {100,0});
    QVERIFY(doc.editProperties({a,b}, {{PropertyEdit::Kind::SetVisible,"reference",{},{},false}}));
    QVERIFY(doc.addWire(makeTerminalEndpoint(a,1), {}, makeTerminalEndpoint(b,0)));
    QSvgRenderer plain(SchematicSvgExporter::render(doc));
    // Artwork runs from -20 to 120, with a half-unit stroke on each side
    // and a ten-unit export margin. The resistor body is ten units tall.
    QCOMPARE(plain.viewBoxF(), QRectF(0,0,161,31));

    Document rotated;
    const auto diode = rotated.addComponent(SymbolIds::Diode, {100,-50}, Rotation::Deg90);
    QVERIFY(rotated.editProperties({diode}, {{PropertyEdit::Kind::SetVisible,"reference",{},{},false}}));
    const auto normal = SchematicSvgExporter::render(rotated);
    QVERIFY(rotated.setComponentMirrored(diode, true));
    const auto mirrored = SchematicSvgExporter::render(rotated);
    QSvgRenderer renderer(mirrored);
    QVERIFY(renderer.isValid());
    QCOMPARE(renderer.viewBoxF(), QRectF(0,0,31,61));
    QVERIFY(normal != mirrored);
    // Fixed model-space probes: cathode bar is above the centre after
    // mirroring before rotation, rather than below it.
    QImage image(124,244,QImage::Format_ARGB32_Premultiplied);
    image.fill(Qt::transparent);
    { QPainter painter(&image); renderer.render(&painter); }
    QCOMPARE(image.pixelColor(62,102), QColor(Qt::black)); // (100,-55), on the cathode bar
    QCOMPARE(image.pixelColor(0,0), QColor(Qt::white));
}

void SchematicExportTests::potentiometerArtworkTracksTerminals()
{
    for (const Rotation rotation : {Rotation::Deg0, Rotation::Deg90,
                                      Rotation::Deg180, Rotation::Deg270}) {
        Document document;
        const auto id = document.addComponent(SymbolIds::Potentiometer, {100, -50}, rotation);
        QVERIFY(document.setComponentMirrored(id, true));
        const Component &component = *document.component(id);
        const LibrarySymbol &symbol = *document.symbol(component.symbolId());
        ExportScene scene;
        scene.bindDocument(&document);
        const ComponentItem *artwork = nullptr;
        for (auto *item : scene.items()) {
            if (auto *candidate = qgraphicsitem_cast<ComponentItem *>(item))
                artwork = candidate;
        }
        QVERIFY(artwork);
        for (TerminalId terminal = 0; terminal < symbol.terminals.size(); ++terminal) {
            QCOMPARE(artwork->mapToScene(symbol.terminals[terminal].offset),
                     document.terminalPosition(component, terminal));
        }
    }
}

void SchematicExportTests::powerManagementLeadTipsRender()
{
    struct Pin {
        QString name;
        QPointF position;
    };
    const QMap<QString, QVector<Pin>> symbols{
        {"SwitchedCapacitorInverter", {{"BOOST", {50, -30}}, {"CAP+", {-50, -30}},
            {"GND", {0, 50}}, {"CAP-", {-50, 30}}, {"VOUT", {50, -10}},
            {"LV", {50, 10}}, {"OSC", {50, 30}}, {"V+", {0, -50}}}},
        {"ThreeTerminalRegulator", {{"IN", {-30, 0}}, {"OUT", {30, 0}}, {"GND", {0, 30}}}},
    };
    for (auto entry = symbols.cbegin(); entry != symbols.cend(); ++entry) {
        const SymbolId symbolId(entry.key());
        Document document;
        const auto id = document.addComponent(symbolId, {});
        const LibrarySymbol *symbol = document.symbol(symbolId);
        QVERIFY(symbol);
        QCOMPARE(symbol->terminals.size(), entry->size());
        const auto *component = document.component(id);
        QVERIFY(component);
        SchematicScene scene;
        scene.bindDocument(&document);
        const QRectF source = scene.itemsBoundingRect().adjusted(-10, -10, 10, 10);
        QSvgRenderer renderer(SchematicSvgExporter::render(document));
        QVERIFY(renderer.isValid());
        QCOMPARE(renderer.viewBoxF().size(), source.size());
        QImage canvas((source.size() * 4).toSize(), QImage::Format_RGB32);
        canvas.fill(Qt::white);
        QImage svg = canvas;
        { QPainter painter(&canvas); scene.render(&painter, QRectF(canvas.rect()), source); }
        { QPainter painter(&svg); renderer.render(&painter, QRectF(svg.rect())); }
        for (int i = 0; i < entry->size(); ++i) {
            const auto &pin = entry->at(i);
            QCOMPARE(symbol->terminals[i].name, pin.name);
            QCOMPARE(document.terminalPosition(*component, i), pin.position);
            const QPoint pixel = ((pin.position - source.topLeft()) * 4).toPoint();
            QCOMPARE(canvas.pixelColor(pixel), QColor(Qt::black));
            QCOMPARE(svg.pixelColor(pixel), QColor(Qt::black));
        }
        if (entry.key() == "SwitchedCapacitorInverter") {
            const QByteArray numbered = SchematicSvgExporter::render(document);
            QVERIFY(document.setSymbolLayout(id, "pin_numbers", "hidden"));
            QCOMPARE(document.component(id)->symbolId(), SymbolId("SwitchedCapacitorInverter.NoPinNumbers"));
            for (int i = 0; i < entry->size(); ++i)
                QCOMPARE(document.terminalPosition(*document.component(id), i), entry->at(i).position);
            const QByteArray unnumbered = SchematicSvgExporter::render(document);
            QVERIFY(unnumbered != numbered);
            auto loaded = Document::fromJsonBytes(document.toJsonBytes());
            QVERIFY(loaded.document);
            QCOMPARE(SchematicSvgExporter::render(*loaded.document), unnumbered);
            QVERIFY(loaded.document->setSymbolLayout(id, "pin_numbers", "shown"));
            QCOMPARE(SchematicSvgExporter::render(*loaded.document), numbered);
        }
    }
}

void SchematicExportTests::liveEditingStateIsExcluded()
{
    Document doc;
    const auto a = doc.addComponent(SymbolIds::Resistor, {});
    const auto b = doc.addComponent(SymbolIds::Resistor, {100,0});
    const auto wire = doc.addWire(makeTerminalEndpoint(a,1), {}, makeTerminalEndpoint(b,0));
    QVERIFY(wire);
    const auto baseline = SchematicSvgExporter::render(doc);
    const auto before = doc.toJsonBytes();
    ExportScene scene;
    scene.bindDocument(&doc);
    scene.restoreSelection({{a},{*wire}});
    QCOMPARE(SchematicSvgExporter::render(doc), baseline);
    scene.setEditMode(SchematicScene::EditMode::DrawWire);
    scene.press({20,0}); scene.press({20,200}); // unfinished draft, terminal indicators visible
    QCOMPARE(SchematicSvgExporter::render(doc), baseline);
    QCOMPARE(scene.editMode(), SchematicScene::EditMode::DrawWire);
    QCOMPARE(doc.toJsonBytes(), before);
}

void SchematicExportTests::fileFailuresPreserveExistingOutput()
{
    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    const auto path = directory.filePath("drawing.svg");
    QFile existing(path);
    QVERIFY(existing.open(QIODevice::WriteOnly));
    QCOMPARE(existing.write("keep-me"), qint64(7)); existing.close();
    QString error;
    Document empty;
    QVERIFY(!SchematicSvgExporter::write(empty, path, &error));
    QVERIFY(!error.isEmpty());
    QVERIFY(existing.open(QIODevice::ReadOnly));
    QCOMPARE(existing.readAll(), QByteArray("keep-me")); existing.close();
    Document doc;
    doc.addComponent(SymbolIds::Resistor, {});
    QVERIFY(!SchematicSvgExporter::write(doc, directory.filePath("missing/drawing.svg"), &error));
    QVERIFY(!error.isEmpty());
    QVERIFY(SchematicSvgExporter::write(doc, path, &error));
    QVERIFY(error.isEmpty());
    QVERIFY(existing.open(QIODevice::ReadOnly));
    QSvgRenderer renderer(existing.readAll());
    QVERIFY(renderer.isValid());
}

QTEST_MAIN(SchematicExportTests)
#include "tst_schematicexport.moc"

void SchematicExportTests::handDrawnExportMatchesSceneAndTopology()
{
    Document doc;
    const auto a=doc.addComponent(SymbolIds::Resistor,{});
    const auto b=doc.addComponent(SymbolIds::Resistor,{100,0});
    const auto wire=doc.addWire(makeTerminalEndpoint(a,1),{},makeTerminalEndpoint(b,0)); QVERIFY(wire);
    const auto vertices=doc.wire(*wire)->vertices;
    const auto nets=doc.computeNets();
    const auto standard=SchematicSvgExporter::render(doc,DrawingOptions{});
    DrawingOptions hand; hand.style=DrawingStyle::HandDrawn;
    const auto bytes=SchematicSvgExporter::render(doc,hand);
    QVERIFY(bytes!=standard);
    QCOMPARE(bytes,SchematicSvgExporter::render(doc,hand));
    QCOMPARE(doc.wire(*wire)->vertices,vertices);
    const auto styledNets=doc.computeNets();
    QCOMPARE(styledNets.size(),nets.size());
    for(int i=0; i<nets.size(); ++i) QCOMPARE(styledNets[i].terminals,nets[i].terminals);
    auto loaded=Document::fromJsonBytes(doc.toJsonBytes()); QVERIFY(loaded.document);
    QCOMPARE(SchematicSvgExporter::render(*loaded.document,hand),bytes);
    SchematicScene scene; scene.setDrawingOptions(hand); scene.bindDocument(&doc);
    const QRectF padded = scene.itemsBoundingRect().adjusted(-10, -10, 10, 10);
    QSvgRenderer renderer(bytes); QVERIFY(renderer.isValid());
    const QSize size(qCeil(padded.width()), qCeil(padded.height()));
    QCOMPARE(renderer.defaultSize(), size);
    QCOMPARE(renderer.viewBoxF(), QRectF(QPointF(), QSizeF(size)));
    QRectF source = renderer.viewBoxF();
    source.moveCenter(padded.center());
    QImage canvas(800,400,QImage::Format_ARGB32_Premultiplied); canvas.fill(Qt::white);
    QImage svg=canvas;
    { QPainter p(&canvas); p.setRenderHint(QPainter::Antialiasing); scene.render(&p,QRectF(canvas.rect()),source,Qt::IgnoreAspectRatio); }
    { QPainter p(&svg); renderer.render(&p,QRectF(svg.rect())); }
    int black=0, disagreements=0;
    for(int y=0; y<svg.height(); ++y) for(int x=0; x<svg.width(); ++x) {
        const bool exported=svg.pixelColor(x,y).lightness()<128;
        const bool displayed=canvas.pixelColor(x,y).lightness()<128;
        if(exported) ++black;
        if(exported!=displayed) ++disagreements;
    }
    QVERIFY(black>100);
    QVERIFY2(disagreements<2000,qPrintable(QString::number(disagreements)));
    QCOMPARE(svg.pixelColor(0,0),QColor(Qt::white));
    QVERIFY(svg.save(QCoreApplication::applicationDirPath()+"/hand-drawn-export.png"));
}

void SchematicExportTests::drawingOptionsExportAndReview()
{
    // Double outlines must not cancel the filled body's hit area or its fill.
    QPainterPath body; body.addRect(QRectF(5,5,30,30));
    ComponentPrimitiveItem filled(body,SymbolRenderer::handDrawnPath(body,123));
    filled.setBrush(Qt::white); filled.setPen(QPen(Qt::black,1));
    QVERIFY(filled.shape().contains(QPointF(20,20)));
    QImage probe(40,40,QImage::Format_ARGB32_Premultiplied); probe.fill(Qt::blue);
    { QPainter p(&probe); QStyleOptionGraphicsItem option; filled.paint(&p,&option,nullptr); }
    QCOMPARE(probe.pixelColor(20,20),QColor(Qt::white));
    QCOMPARE(probe.pixelColor(0,0),QColor(Qt::blue));
    QImage review(1200,640,QImage::Format_ARGB32_Premultiplied); review.fill(Qt::white);
    QPainter sheet(&review);
    for(int mode=0;mode<4;++mode) {
        Document doc;
        const auto a=doc.addComponent(SymbolIds::Capacitor,{});
        const auto b=doc.addComponent(SymbolIds::Capacitor,{100,0});
        QVERIFY(doc.addWire(makeTerminalEndpoint(a,1),{},makeTerminalEndpoint(b,0)));
        doc.addComponent(SymbolIds::ValveTriodeWithHeaters,{160,0});
        doc.addComponent(SymbolIds::OpAmpGrid10,{240,0});
        DrawingOptions options; options.style=DrawingStyle::HandDrawn;
        options.variation=mode%2 ? DrawingVariation::Consistent : DrawingVariation::Individual;
        options.strokes=mode/2+1;
        options.looseness=mode/2 ? 2.5 : 1.0;
        const auto data=SchematicSvgExporter::render(doc,options); QVERIFY(!data.isEmpty());
        QCOMPARE(data,SchematicSvgExporter::render(doc,options));
        auto loaded=Document::fromJsonBytes(doc.toJsonBytes()); QVERIFY(loaded.document);
        QCOMPARE(data,SchematicSvgExporter::render(*loaded.document,options));
        QSvgRenderer renderer(data); QVERIFY(renderer.isValid());
        const QRectF panel((mode%2)*600,(mode/2)*320,600,320);
        sheet.setPen(Qt::black); sheet.drawText(panel.adjusted(15,5,-5,-5),Qt::AlignTop|Qt::AlignLeft,
            QString(mode%2 ? "Consistent" : "Individual") + (mode/2 ? " / Double / 250%" : " / Single / 100%"));
        renderer.render(&sheet,panel.adjusted(10,35,-10,-10));
        if(mode==3) {
            QImage image(900,360,QImage::Format_ARGB32_Premultiplied); image.fill(Qt::transparent);
            { QPainter p(&image); renderer.render(&p); }
            QCOMPARE(image.pixelColor(0,0),QColor(Qt::white));
            SchematicScene scene; scene.setDrawingOptions(options); scene.bindDocument(&doc);
            const auto bounds=scene.itemsBoundingRect().adjusted(-10,-10,10,10);
            QCOMPARE(renderer.defaultSize(), QSize(qCeil(bounds.width()), qCeil(bounds.height())));
            // The filled op-amp body stays opaque white with two unfilled outlines.
            bool filled=false;
            for(auto *item : scene.items()) if(auto *component=qgraphicsitem_cast<ComponentItem *>(item)) {
                if(component->componentId()!=doc.components().last().id()) continue;
                for(auto *child:component->childItems()) if(auto *p=qgraphicsitem_cast<QGraphicsPathItem *>(child)) {
                    if(p->brush().color()==Qt::white && p->brush().style()!=Qt::NoBrush) filled=true;
                }
            }
            QVERIFY(filled);
        }
    }
    sheet.end(); QVERIFY(review.save(QCoreApplication::applicationDirPath()+"/drawing-options-review.png"));
}

void SchematicExportTests::globalFontsReachSvgAndNoteLayout()
{
    const auto oldOrg=QCoreApplication::organizationName(), oldApp=QCoreApplication::applicationName();
    const auto oldFormat=QSettings::defaultFormat();
    QTemporaryDir settingsDirectory; QVERIFY(settingsDirectory.isValid());
    QCoreApplication::setOrganizationName("SchematicFontTests"); QCoreApplication::setApplicationName("Fonts");
    QSettings::setDefaultFormat(QSettings::IniFormat);
    QSettings::setPath(QSettings::IniFormat,QSettings::UserScope,settingsDirectory.path());
    const auto restoreSettingsContext=qScopeGuard([&] {
        QSettings::setDefaultFormat(oldFormat);
        QCoreApplication::setOrganizationName(oldOrg); QCoreApplication::setApplicationName(oldApp);
    });
    QSettings settings;
    const QStringList keys={"appearance/schematicFontFamily","appearance/labelFontSize","appearance/noteFontSize"};
    QVariantList saved; for(const auto &key:keys) { saved.append(settings.value(key)); settings.remove(key); }
    const auto cleanup=qScopeGuard([&] {
        for(int i=0;i<keys.size();++i) { if(saved[i].isValid()) settings.setValue(keys[i],saved[i]); else settings.remove(keys[i]); }
    });
    Document doc; doc.addComponent(SymbolIds::Resistor,{});
    const auto id=doc.addNote({0,40},"A longer wrapped note for font layout",100);
    const auto before=doc.toJsonBytes();
    const NoteItem normal(*doc.note(id)); const qreal oldHeight=normal.boundingRect().height();
    settings.setValue(keys[0],"Courier New"); settings.setValue(keys[1],12); settings.setValue(keys[2],20);
    NoteItem larger(*doc.note(id)); QVERIFY(larger.boundingRect().height()>oldHeight);
    const auto bytes=SchematicSvgExporter::render(doc); QSvgRenderer renderer(bytes); QVERIFY(renderer.isValid());
    QXmlStreamReader xml(bytes); bool family=false, labelSize=false, noteSize=false;
    while(!xml.atEnd()) {
        xml.readNext(); if(!xml.isStartElement())continue;
        const auto attributes=xml.attributes();
        if(attributes.value("font-family")==QStringLiteral("Courier New")) family=true;
        if(attributes.value("font-size")==QStringLiteral("12")) labelSize=true;
        if(attributes.value("font-size")==QStringLiteral("20")) noteSize=true;
    }
    QVERIFY(!xml.hasError()); QVERIFY(family); QVERIFY(labelSize); QVERIFY(noteSize);
    QCOMPARE(doc.toJsonBytes(),before);
    QImage image(renderer.defaultSize()*3,QImage::Format_ARGB32_Premultiplied); image.fill(Qt::white);
    { QPainter p(&image); renderer.render(&p); }
    QVERIFY(image.save(QCoreApplication::applicationDirPath()+"/font-export.png"));
}

void SchematicExportTests::fontEmbeddingPermissions()
{
    QVERIFY(SvgFontEmbedder::embeddingPermitted(0x0000)); // Installable.
    QVERIFY(SvgFontEmbedder::embeddingPermitted(0x0004)); // Preview & print.
    QVERIFY(SvgFontEmbedder::embeddingPermitted(0x0008)); // Editable.
    QVERIFY(SvgFontEmbedder::embeddingPermitted(0x0108)); // No subsetting: the whole font is embedded.
    QVERIFY(!SvgFontEmbedder::embeddingPermitted(0x0002)); // Restricted.
    QVERIFY(SvgFontEmbedder::embeddingPermitted(0x0006)); // Older fonts: least restrictive wins.
    QVERIFY(!SvgFontEmbedder::embeddingPermitted(0x0200)); // Bitmap only.
    QVERIFY(!SvgFontEmbedder::embeddingPermitted(0x0208));
}

void SchematicExportTests::sfntAssemblyChecksums()
{
    const QByteArray head(54, '\x11'); // checkSumAdjustment must be recomputed.
    const QMap<QByteArray, QByteArray> tables{{"head", head}, {"cmap", "abc"}, {"OS/2", QByteArray(7, 'x')}};
    const QByteArray font = SvgFontEmbedder::buildSfnt(tables);
    const auto *data = font.constData();
    QCOMPARE(qFromBigEndian<quint32>(data), 0x00010000u);
    QCOMPARE(qFromBigEndian<quint16>(data + 4), quint16(3));
    QCOMPARE(qFromBigEndian<quint16>(data + 6), quint16(32)); // searchRange
    QCOMPARE(qFromBigEndian<quint16>(data + 8), quint16(1)); // entrySelector
    QCOMPARE(qFromBigEndian<quint16>(data + 10), quint16(16)); // rangeShift
    QCOMPARE(font.size() % 4, 0);
    quint32 total = 0;
    for (qsizetype i = 0; i + 4 <= font.size(); i += 4) total += qFromBigEndian<quint32>(data + i);
    QCOMPARE(total, 0xB1B0AFBAu);
    QByteArray previous;
    for (int i = 0; i < 3; ++i) {
        const char *record = data + 12 + i * 16;
        const QByteArray tag(record, 4);
        QVERIFY(previous < tag); previous = tag;
        const auto offset = qFromBigEndian<quint32>(record + 8), length = qFromBigEndian<quint32>(record + 12);
        QCOMPARE(offset % 4, 0u);
        QCOMPARE(length, quint32(tables.value(tag).size()));
        if (tag != "head") QCOMPARE(font.mid(offset, length), tables.value(tag));
    }
    QVERIFY(SvgFontEmbedder::buildSfnt({{"CFF ", "x"}}).startsWith("OTTO"));
    const QByteArray style = SvgFontEmbedder::styleElement("A<B'&", "font");
    QXmlStreamReader xml("<svg>" + style + "</svg>");
    QString css; while (!xml.atEnd()) { xml.readNext(); if (xml.isCharacters()) css += xml.text(); }
    QVERIFY(!xml.hasError());
    QVERIFY2(css.contains(QStringLiteral("font-family:'A<B\\'&'")), qPrintable(css));
}

void SchematicExportTests::svgFontEmbeddingFollowsPreference()
{
    const auto oldOrg=QCoreApplication::organizationName(), oldApp=QCoreApplication::applicationName();
    const auto oldFormat=QSettings::defaultFormat();
    QTemporaryDir settingsDirectory; QVERIFY(settingsDirectory.isValid());
    QCoreApplication::setOrganizationName("SchematicFontTests"); QCoreApplication::setApplicationName("FontEmbedding");
    QSettings::setDefaultFormat(QSettings::IniFormat);
    QSettings::setPath(QSettings::IniFormat,QSettings::UserScope,settingsDirectory.path());
    const auto restoreSettingsContext=qScopeGuard([&] {
        QSettings::setDefaultFormat(oldFormat);
        QCoreApplication::setOrganizationName(oldOrg); QCoreApplication::setApplicationName(oldApp);
    });
    QSettings settings; settings.clear();
    const auto cleanup=qScopeGuard([&] { settings.clear(); });

    // Prefer the maintainer's handwriting font; otherwise any embeddable default.
    QString family; QByteArray expected;
    for (const QString &candidate : {QStringLiteral("Patrick Hand"), QFont().family(), QStringLiteral("DejaVu Sans")}) {
        expected = SvgFontEmbedder::fontData(candidate);
        if (!expected.isEmpty()) { family = candidate; break; }
    }
    if (family.isEmpty()) QSKIP("No installed font permits embedding.");
    qInfo() << "Embedding test font:" << family << expected.size() << "bytes";
    settings.setValue("appearance/schematicFontFamily", family);

    Document doc; doc.addComponent(SymbolIds::Resistor,{});
    QString error, warning;
    QVERIFY(!SchematicSvgExporter::render(doc, &error, &warning).contains("@font-face"));
    QVERIFY(warning.isEmpty());

    settings.setValue("export/embedSvgFont", true);
    const QByteArray bytes = SchematicSvgExporter::render(doc, &error, &warning);
    QVERIFY2(error.isEmpty(), qPrintable(error)); QVERIFY2(warning.isEmpty(), qPrintable(warning));
    QSvgRenderer renderer(bytes); QVERIFY(renderer.isValid());
    QXmlStreamReader xml(bytes); QString css; bool inStyle=false; int depth=0, styleDepth=-1;
    while (!xml.atEnd()) {
        xml.readNext();
        if (xml.isStartElement()) { ++depth; if (xml.name()==QStringLiteral("style")) { inStyle=true; styleDepth=depth; } }
        if (xml.isEndElement()) { if (depth==styleDepth) inStyle=false; --depth; }
        if (inStyle && xml.isCharacters()) css += xml.text();
    }
    QVERIFY(!xml.hasError());
    QCOMPARE(styleDepth, 3); // svg > defs > style
    QVERIFY(bytes.indexOf("<style") < bytes.indexOf("<title"));
    const auto start = css.indexOf("base64,"), end = css.indexOf(')', start);
    QVERIFY(start > 0 && end > start);
    const QByteArray decoded = QByteArray::fromBase64(css.mid(start + 7, end - start - 7).toLatin1());
    QCOMPARE(decoded, expected);
    const int id = QFontDatabase::addApplicationFontFromData(decoded);
    QVERIFY(id >= 0);
    QVERIFY(QFontDatabase::applicationFontFamilies(id).contains(family, Qt::CaseInsensitive));
    QFontDatabase::removeApplicationFont(id);

    // A missing font still exports, without the font, and says why.
    settings.setValue("appearance/schematicFontFamily", "No Such Schematic Font 7Q");
    const QByteArray fallback = SchematicSvgExporter::render(doc, &error, &warning);
    QVERIFY(!fallback.isEmpty()); QVERIFY(error.isEmpty());
    QVERIFY(!fallback.contains("@font-face"));
    QVERIFY2(warning.contains("not installed"), qPrintable(warning));

    // A hand-drawn drawing embeds the hand-drawn font, not the Standard one.
    settings.setValue("appearance/handDrawnFontFamily", family);
    settings.setValue("drawing/style", "hand-drawn");
    const QByteArray hand = SchematicSvgExporter::render(doc, &error, &warning);
    QVERIFY2(warning.isEmpty(), qPrintable(warning));
    QVERIFY(hand.contains("@font-face"));
}

void SchematicExportTests::exportUsesDrawingStyleFonts()
{
    const auto oldOrg=QCoreApplication::organizationName(), oldApp=QCoreApplication::applicationName();
    const auto oldFormat=QSettings::defaultFormat();
    QTemporaryDir settingsDirectory; QVERIFY(settingsDirectory.isValid());
    QCoreApplication::setOrganizationName("SchematicFontTests"); QCoreApplication::setApplicationName("StyleFonts");
    QSettings::setDefaultFormat(QSettings::IniFormat);
    QSettings::setPath(QSettings::IniFormat,QSettings::UserScope,settingsDirectory.path());
    const auto restoreSettingsContext=qScopeGuard([&] {
        QSettings::setDefaultFormat(oldFormat);
        QCoreApplication::setOrganizationName(oldOrg); QCoreApplication::setApplicationName(oldApp);
    });
    QSettings settings; settings.clear();
    const auto cleanup=qScopeGuard([&] { settings.clear(); });
    settings.setValue("appearance/schematicFontFamily","Courier New");
    settings.setValue("appearance/labelFontSize",17); settings.setValue("appearance/noteFontSize",23);
    Document doc; doc.addComponent(SymbolIds::Resistor,{});
    doc.addNote({0,40},"A note",100);
    const auto attributes=[](const QByteArray &bytes) {
        QSet<QString> families, sizes; QXmlStreamReader xml(bytes);
        while(!xml.atEnd()) {
            xml.readNext(); if(!xml.isStartElement())continue;
            const auto a=xml.attributes();
            if(a.hasAttribute("font-family")) families.insert(a.value("font-family").toString());
            if(a.hasAttribute("font-size")) sizes.insert(a.value("font-size").toString());
        }
        return std::make_pair(families,sizes);
    };
    // Unset hand-drawn settings follow Standard.
    settings.setValue("drawing/style","hand-drawn");
    auto [families, sizes]=attributes(SchematicSvgExporter::render(doc));
    QVERIFY(families.contains("Courier New")); QVERIFY(sizes.contains("17")); QVERIFY(sizes.contains("23"));
    settings.setValue("appearance/handDrawnFontFamily","Times New Roman");
    settings.setValue("appearance/handDrawnLabelFontSize",9); settings.setValue("appearance/handDrawnNoteFontSize",14);
    std::tie(families, sizes)=attributes(SchematicSvgExporter::render(doc));
    QVERIFY(families.contains("Times New Roman")); QVERIFY(!families.contains("Courier New"));
    QVERIFY(sizes.contains("9")); QVERIFY(sizes.contains("14")); QVERIFY(!sizes.contains("17")); QVERIFY(!sizes.contains("23"));
    settings.setValue("drawing/style","standard");
    std::tie(families, sizes)=attributes(SchematicSvgExporter::render(doc));
    QVERIFY(families.contains("Courier New")); QVERIFY(!families.contains("Times New Roman"));
    QVERIFY(sizes.contains("17")); QVERIFY(!sizes.contains("9")); QVERIFY(!sizes.contains("14"));
}

void SchematicExportTests::commandLineExport()
{
    const auto oldOrg=QCoreApplication::organizationName(), oldApp=QCoreApplication::applicationName();
    const auto oldFormat=QSettings::defaultFormat();
    QTemporaryDir settingsDirectory; QVERIFY(settingsDirectory.isValid());
    QCoreApplication::setOrganizationName("SchematicCliTests"); QCoreApplication::setApplicationName("Cli");
    QSettings::setDefaultFormat(QSettings::IniFormat);
    QSettings::setPath(QSettings::IniFormat,QSettings::UserScope,settingsDirectory.path());
    const auto restoreSettingsContext=qScopeGuard([&] {
        QSettings::setDefaultFormat(oldFormat);
        QCoreApplication::setOrganizationName(oldOrg); QCoreApplication::setApplicationName(oldApp);
    });
    QSettings settings; settings.clear();
    const auto cleanup=qScopeGuard([&] { settings.clear(); });

    struct Result { int code; QString out, err; };
    const auto run=[](QStringList arguments) {
        arguments.prepend("schematic-cli");
        QString out, err; QTextStream outStream(&out), errStream(&err);
        const int code=CommandLineExport::run(arguments,outStream,errStream);
        outStream.flush(); errStream.flush();
        return Result{code,out,err};
    };

    auto result=run({"--help"});
    QCOMPARE(result.code,0); QVERIFY(result.out.contains("--export-svg")); QVERIFY(result.out.contains("--drawing-style"));
    result=run({"--version"}); QCOMPARE(result.code,0); QVERIFY(!result.out.isEmpty());

    QTemporaryDir directory; QVERIFY(directory.isValid());
    Document doc; doc.addComponent(SymbolIds::Resistor,{});
    doc.addNote({0,40},"Command-line note",100);
    const QString input=directory.filePath("drawing.schematic");
    { QFile file(input); QVERIFY(file.open(QIODevice::WriteOnly)); file.write(doc.toJsonBytes()); }
    const QString output=directory.filePath("drawing.svg");

    // Usage errors exit with 2 and write nothing.
    for(const QStringList &arguments : {QStringList{}, QStringList{input}, QStringList{"--export-svg",output},
             QStringList{"--export-svg",output,input,input}, QStringList{"--export-svg",output,"--drawing-style","sketchy",input},
             QStringList{"--unknown","--export-svg",output,input}, QStringList{input,"--export-svg"}}) {
        result=run(arguments);
        QVERIFY2(result.code==2, qPrintable(arguments.join(' ')));
        QVERIFY(result.err.contains("--help")); QVERIFY(!QFile::exists(output));
    }

    // Load failures exit with 1.
    result=run({"--export-svg",output,directory.filePath("missing.schematic")});
    QCOMPARE(result.code,1); QVERIFY(result.err.contains("Could not open")); QVERIFY(!QFile::exists(output));
    const QString broken=directory.filePath("broken.schematic");
    { QFile file(broken); QVERIFY(file.open(QIODevice::WriteOnly)); file.write("{\"formatVersion\": 99}"); }
    result=run({"--export-svg",output,broken});
    QCOMPARE(result.code,1); QVERIFY(result.err.contains("could not be loaded")); QVERIFY(!QFile::exists(output));

    const auto readOutput=[&] { QFile file(output); return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray(); };
    DrawingOptions hand; hand.style=DrawingStyle::HandDrawn;
    const QByteArray standard=SchematicSvgExporter::render(doc,DrawingOptions{});
    const QByteArray handDrawn=SchematicSvgExporter::render(doc,hand);
    QVERIFY(standard!=handDrawn);

    // Success matches File > SVG Export with the saved style.
    result=run({"--export-svg",output,input});
    QVERIFY2(result.code==0, qPrintable(result.err)); QVERIFY(result.err.isEmpty()); QVERIFY(result.out.isEmpty());
    QCOMPARE(readOutput(),standard);
    settings.setValue("drawing/style","hand-drawn");
    result=run({input,"--export-svg",output});
    QCOMPARE(result.code,0); QCOMPARE(readOutput(),handDrawn);

    // --drawing-style overrides for this run only.
    result=run({"--export-svg",output,"--drawing-style","standard",input});
    QCOMPARE(result.code,0); QCOMPARE(readOutput(),standard);
    QVERIFY(DrawingOptions::saved().handDrawn());
    settings.setValue("drawing/style","standard");
    result=run({"--drawing-style","hand-drawn","--export-svg",output,input});
    QCOMPARE(result.code,0); QCOMPARE(readOutput(),handDrawn);
    QVERIFY(!DrawingOptions::saved().handDrawn());

    // Write failures exit with 1 and leave an existing output untouched.
    result=run({"--export-svg",directory.filePath("no-such-folder/out.svg"),input});
    QCOMPARE(result.code,1); QVERIFY(result.err.contains("Could not export"));
    QCOMPARE(readOutput(),handDrawn);

    // Font-embedding problems are warnings; the export still succeeds.
    settings.setValue("export/embedSvgFont",true);
    settings.setValue("appearance/schematicFontFamily","No Such Schematic Font 7Q");
    result=run({"--export-svg",output,input});
    QCOMPARE(result.code,0); QVERIFY(result.err.startsWith("warning: ")); QVERIFY(result.err.contains("not installed"));
    QVERIFY(!readOutput().contains("@font-face"));
}

void SchematicExportTests::consoleProgramExports()
{
    // Runs the built schematic-cli. Results do not depend on the user's saved
    // style because --drawing-style is given explicitly.
    QTemporaryDir directory; QVERIFY(directory.isValid());
    Document doc; doc.addComponent(SymbolIds::Resistor,{});
    const QString input=directory.filePath("drawing.schematic");
    { QFile file(input); QVERIFY(file.open(QIODevice::WriteOnly)); file.write(doc.toJsonBytes()); }
    const auto run=[](const QStringList &arguments) {
        QProcess process; process.start(QStringLiteral(SCHEMATIC_CLI_PATH), arguments);
        if(!process.waitForFinished(30000)) { process.kill(); return std::make_pair(-1,QByteArray()); }
        return std::make_pair(process.exitStatus()==QProcess::NormalExit ? process.exitCode() : -1,
                              process.readAllStandardError());
    };
    const auto read=[](const QString &path) { QFile file(path); return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray(); };
    const QString standard=directory.filePath("standard.svg"), hand=directory.filePath("hand.svg");
    auto result=run({"--export-svg",standard,"--drawing-style","standard",input});
    QVERIFY2(result.first==0, result.second.constData());
    result=run({"--export-svg",hand,"--drawing-style","hand-drawn",input});
    QVERIFY2(result.first==0, result.second.constData());
    QVERIFY(!read(standard).isEmpty()); QVERIFY(!read(hand).isEmpty());
    QVERIFY(read(standard)!=read(hand));
    QVERIFY(QSvgRenderer(read(standard)).isValid());
    result=run({"--export-svg",standard});
    QCOMPARE(result.first,2); QVERIFY(result.second.contains("--help"));
    result=run({"--export-svg",directory.filePath("out.svg"),directory.filePath("missing.schematic")});
    QCOMPARE(result.first,1); QVERIFY(result.second.contains("Could not open"));
}
