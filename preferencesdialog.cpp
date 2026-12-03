#include "preferencesdialog.h"
#include "schematicfont.h"

#include <QDialogButtonBox>
#include <QTabWidget>
#include <QVBoxLayout>
#include <QDoubleSpinBox>
#include <QFormLayout>
#include <QGridLayout>
#include <QSettings>
#include <QCheckBox>
#include <QLabel>
#include <QComboBox>
#include <QGroupBox>
#include <QFontComboBox>
#include <QSpinBox>
#include <cmath>

qreal PreferencesDialog::savedPropertyBlockGridSpacing()
{
    bool ok = false;
    const auto value = QSettings().value("appearance/propertyBlockGridSpacing", 2.0).toDouble(&ok);
    return ok && std::isfinite(value) && value >= 0.1 && value <= 1000.0 ? value : 2.0;
}

qreal PreferencesDialog::propertyBlockGridSpacing() const { return m_propertyGrid->value(); }

bool PreferencesDialog::savedCadStyleMouseWheel()
{
    return QSettings().value("general/cadStyleMouseWheel", true).toBool();
}

bool PreferencesDialog::cadStyleMouseWheel() const { return m_cadStyleMouseWheel->isChecked(); }

bool PreferencesDialog::savedKeepPlacingSymbols()
{
    return QSettings().value("general/keepPlacingSymbols", false).toBool();
}

bool PreferencesDialog::keepPlacingSymbols() const { return m_keepPlacingSymbols->isChecked(); }

PreferencesDialog::PreferencesDialog(QWidget *parent)
    : QDialog(parent)
{
    setObjectName("preferencesDialog");
    setWindowTitle(tr("Preferences"));
    resize(620, 520);

    auto *layout = new QVBoxLayout(this);
    auto *tabs = new QTabWidget(this);
    tabs->setObjectName("preferencesTabs");
    auto *general = new QWidget(tabs);
    general->setObjectName("generalPreferencesPage");
    auto *generalLayout = new QVBoxLayout(general);
    m_cadStyleMouseWheel = new QCheckBox(tr("CAD-style mouse wheel"), general);
    m_cadStyleMouseWheel->setObjectName("cadStyleMouseWheel");
    m_cadStyleMouseWheel->setChecked(savedCadStyleMouseWheel());
    generalLayout->addWidget(m_cadStyleMouseWheel);
    auto *wheelHelp = new QLabel(tr("When enabled, the wheel zooms and Ctrl+wheel scrolls vertically. "
                                    "When disabled, the wheel scrolls and Ctrl+wheel zooms."), general);
    wheelHelp->setWordWrap(true);
    generalLayout->addWidget(wheelHelp);
    m_keepPlacingSymbols = new QCheckBox(tr("Keep placing symbols after placement"), general);
    m_keepPlacingSymbols->setObjectName("keepPlacingSymbols");
    m_keepPlacingSymbols->setChecked(savedKeepPlacingSymbols());
    generalLayout->addWidget(m_keepPlacingSymbols);
    generalLayout->addStretch();
    tabs->addTab(general, tr("General"));
    auto *appearance = new QWidget(tabs);
    appearance->setObjectName("appearancePreferencesPage");
    auto *form = new QFormLayout(appearance);
    m_propertyGrid = new QDoubleSpinBox(appearance);
    m_propertyGrid->setObjectName("propertyBlockGridSpacing");
    m_propertyGrid->setRange(0.1, 1000.0);
    m_propertyGrid->setDecimals(2);
    m_propertyGrid->setSuffix(tr(" units"));
    m_propertyGrid->setValue(savedPropertyBlockGridSpacing());
    form->addRow(tr("Property block grid spacing:"), m_propertyGrid);
    auto *fonts = new QGroupBox(tr("Schematic text - all drawings"), appearance);
    auto *fontGrid = new QGridLayout(fonts);
    fontGrid->addWidget(new QLabel(tr("Standard"), fonts), 0, 1);
    fontGrid->addWidget(new QLabel(tr("Hand-drawn"), fonts), 0, 2);
    fontGrid->addWidget(new QLabel(tr("Font:"), fonts), 1, 0);
    fontGrid->addWidget(new QLabel(tr("Label size:"), fonts), 2, 0);
    fontGrid->addWidget(new QLabel(tr("Note size:"), fonts), 3, 0);
    const auto addStyleColumn = [this, fonts, fontGrid](int column, DrawingStyle style, const QString &prefix,
                                                        QFontComboBox *&family, QSpinBox *&labels, QSpinBox *&notes) {
        family = new QFontComboBox(fonts);
        family->setObjectName(prefix.isEmpty() ? QStringLiteral("schematicFontFamily") : prefix + "FontFamily");
        family->setMinimumContentsLength(12);
        family->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
        family->setCurrentFont(QFont(SchematicFont::family(style)));
        fontGrid->addWidget(family, 1, column);
        const auto sizeBox = [fonts](const QString &name, int value) {
            auto *box = new QSpinBox(fonts);
            box->setObjectName(name); box->setRange(4,72); box->setSuffix(tr(" units")); box->setValue(value);
            return box;
        };
        labels = sizeBox(prefix.isEmpty() ? QStringLiteral("labelFontSize") : prefix + "LabelFontSize",
                         SchematicFont::labelSize(style));
        notes = sizeBox(prefix.isEmpty() ? QStringLiteral("noteFontSize") : prefix + "NoteFontSize",
                        SchematicFont::noteSize(style));
        fontGrid->addWidget(labels, 2, column); fontGrid->addWidget(notes, 3, column);
        auto *preview = new QLabel(tr("R1  100k  C1  47n"), fonts);
        preview->setObjectName(prefix.isEmpty() ? QStringLiteral("schematicFontPreview") : prefix + "FontPreview");
        const auto updatePreview = [family, preview] {
            QFont font = family->currentFont(); font.setPixelSize(18); preview->setFont(font);
        };
        connect(family, &QFontComboBox::currentFontChanged, this, [updatePreview](const QFont &) { updatePreview(); });
        updatePreview(); fontGrid->addWidget(preview, 4, column);
    };
    addStyleColumn(1, DrawingStyle::Standard, QString(), m_fontFamily, m_labelFontSize, m_noteFontSize);
    addStyleColumn(2, DrawingStyle::HandDrawn, QStringLiteral("handDrawn"),
                   m_handDrawnFontFamily, m_handDrawnLabelFontSize, m_handDrawnNoteFontSize);
    m_shownHandDrawnFamily = m_handDrawnFontFamily->currentFont().family();
    m_shownHandDrawnLabelSize = m_handDrawnLabelFontSize->value();
    m_shownHandDrawnNoteSize = m_handDrawnNoteFontSize->value();
    fontGrid->setColumnStretch(1, 1); fontGrid->setColumnStretch(2, 1);
    m_embedSvgFont = new QCheckBox(tr("Embed the drawing's font in SVG exports"), fonts);
    m_embedSvgFont->setObjectName("embedSvgFont");
    m_embedSvgFont->setChecked(SchematicFont::embedInSvg());
    m_embedSvgFont->setToolTip(tr("Exported SVG files carry the font for the drawing's style, so browsers show it "
                                  "without it being installed. Only enable this for fonts whose licence allows redistribution."));
    fontGrid->addWidget(m_embedSvgFont, 5, 0, 1, 3);
    form->addRow(fonts);
    auto *handDrawn = new QGroupBox(tr("Hand-drawn style — current schematic"), appearance);
    m_handDrawnGroup = handDrawn;
    handDrawn->setEnabled(false);
    handDrawn->setObjectName("handDrawnPreferencesGroup");
    auto *drawingForm = new QFormLayout(handDrawn);
    m_drawingVariation = new QComboBox(handDrawn);
    m_drawingVariation->setObjectName("drawingVariationCombo");
    m_drawingVariation->addItems({tr("Individual"), tr("Consistent")});
    m_drawingVariation->setToolTip(tr("Consistent repeats the same hand-drawn artwork for each instance of a symbol"));
    drawingForm->addRow(tr("Variation:"), m_drawingVariation);
    m_drawingStrokes = new QComboBox(handDrawn);
    m_drawingStrokes->setObjectName("drawingStrokesCombo");
    m_drawingStrokes->addItems({tr("Single"), tr("Double")});
    drawingForm->addRow(tr("Strokes:"), m_drawingStrokes);
    m_drawingLooseness = new QDoubleSpinBox(handDrawn);
    m_drawingLooseness->setObjectName("drawingLooseness");
    m_drawingLooseness->setRange(0,300); m_drawingLooseness->setDecimals(0);
    m_drawingLooseness->setSingleStep(10); m_drawingLooseness->setSuffix(tr(" %"));
    m_drawingLooseness->setValue(100);
    m_drawingLooseness->setToolTip(tr("0% keeps exact geometry; 100% is the original hand-drawn look; 300% gives the loosest strokes"));
    drawingForm->addRow(tr("Looseness:"), m_drawingLooseness);
    form->addRow(handDrawn);
    tabs->addTab(appearance, tr("Appearance"));
    layout->addWidget(tabs);

    auto *buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
    connect(buttons, &QDialogButtonBox::accepted, this, [this] {
        // Unset hand-drawn settings keep following Standard unless edited here.
        QSettings settings;
        const auto saveHandDrawn = [&settings](const char *key, const QVariant &value, const QVariant &shown) {
            if (settings.contains(key) || value != shown) settings.setValue(key, value);
        };
        saveHandDrawn("appearance/handDrawnFontFamily", m_handDrawnFontFamily->currentFont().family(),
                      m_shownHandDrawnFamily);
        saveHandDrawn("appearance/handDrawnLabelFontSize", m_handDrawnLabelFontSize->value(), m_shownHandDrawnLabelSize);
        saveHandDrawn("appearance/handDrawnNoteFontSize", m_handDrawnNoteFontSize->value(), m_shownHandDrawnNoteSize);
        QSettings().setValue("appearance/schematicFontFamily", m_fontFamily->currentFont().family());
        QSettings().setValue("appearance/labelFontSize", m_labelFontSize->value());
        QSettings().setValue("appearance/noteFontSize", m_noteFontSize->value());
        QSettings().setValue("export/embedSvgFont", m_embedSvgFont->isChecked());
        QSettings().setValue("appearance/propertyBlockGridSpacing", propertyBlockGridSpacing());
        QSettings().setValue("general/cadStyleMouseWheel", cadStyleMouseWheel());
        QSettings().setValue("general/keepPlacingSymbols", keepPlacingSymbols());
        accept();
    });
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
    layout->addWidget(buttons);
}

void PreferencesDialog::setDrawingOptions(const Document &document)
{
    m_drawingVariation->setCurrentIndex(document.drawingVariation() == DrawingVariation::Consistent ? 1 : 0);
    m_drawingStrokes->setCurrentIndex(document.drawingStrokes()-1);
    m_initialLooseness = document.drawingLooseness();
    m_drawingLooseness->setValue(m_initialLooseness*100);
    m_initialDisplayedLooseness = m_drawingLooseness->value();
    m_handDrawnGroup->setEnabled(document.drawingStyle() == DrawingStyle::HandDrawn);
}

DrawingVariation PreferencesDialog::drawingVariation() const
{
    return m_drawingVariation->currentIndex() == 1 ? DrawingVariation::Consistent : DrawingVariation::Individual;
}
int PreferencesDialog::drawingStrokes() const { return m_drawingStrokes->currentIndex()+1; }
qreal PreferencesDialog::drawingLooseness() const
{
    return m_drawingLooseness->value() == m_initialDisplayedLooseness
        ? m_initialLooseness : m_drawingLooseness->value()/100;
}
