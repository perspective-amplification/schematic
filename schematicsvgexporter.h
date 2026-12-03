#ifndef SCHEMATICSVGEXPORTER_H
#define SCHEMATICSVGEXPORTER_H

#include <QByteArray>
#include <QString>

class Document;

// Export a pristine scene built from the committed document, independent
// of live scene selection, previews, cursor position and view settings.
class SchematicSvgExporter
{
public:
    // When the embed-font preference is on, the schematic font is embedded.
    // If it cannot be, the export still succeeds and warning explains why.
    static QByteArray render(const Document &document, QString *error = nullptr,
                             QString *warning = nullptr);
    static bool write(const Document &document, const QString &path, QString *error = nullptr,
                      QString *warning = nullptr);
};

#endif // SCHEMATICSVGEXPORTER_H
