#include "dfutext.h"

namespace {
DfuTextTranslator g_translator = nullptr;

QString fill(QString text, const QStringList &args)
{
    for (int i = 0; i < args.size(); ++i)
        text.replace(QString("{%1}").arg(i), args[i]);
    return text;
}
}  // namespace

QString dfuText(const QString &en, const QStringList &args)
{
    if (g_translator)
        return g_translator(en, args);
    return fill(en, args);
}

void setDfuTextTranslator(DfuTextTranslator translator)
{
    g_translator = translator;
}
