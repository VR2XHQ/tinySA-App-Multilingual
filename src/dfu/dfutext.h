#pragma once
// Text of the DFU log, progress steps and error messages. The DFU library keeps no UI
// dependency: the window installs a translator, and with none installed the English source
// text (with {0}, {1} … filled in) is used as-is.
#include <QString>
#include <QStringList>

// Translate an English template and substitute {0}, {1} …  (args may be empty).
QString dfuText(const QString &en, const QStringList &args = {});

// Called once by the UI with i18n's trArgs(); nullptr restores plain English.
using DfuTextTranslator = QString (*)(const QString &en, const QStringList &args);
void setDfuTextTranslator(DfuTextTranslator translator);
