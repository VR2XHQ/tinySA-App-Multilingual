#include "i18n.h"
#include "lang_dicts.h"
#include <QAbstractButton>
#include <QAction>
#include <QComboBox>
#include <QSpinBox>
#include <QCoreApplication>
#include <QDir>
#include <QLibraryInfo>
#include <QTranslator>
#include <QDebug>
#include <QDockWidget>
#include <QGroupBox>
#include <QLabel>
#include <QLineEdit>
#include <QLocale>
#include <QTabWidget>
#include <QTableWidget>
#include <QTableWidgetItem>
#include <QWidget>
#include <functional>

namespace {

Lang g_lang = Lang::En;

const QVector<LangDef> &langTable()
{
    static const QVector<LangDef> list = {
        {Lang::En, "en", "English"},   {Lang::Zh, "zh", "中文"},     {Lang::Es, "es", "Español"},
        {Lang::Fr, "fr", "Français"},  {Lang::Pt, "pt", "Português"}, {Lang::Ru, "ru", "Русский"},
        {Lang::Ja, "ja", "日本語"},     {Lang::Ko, "ko", "한국어"},    {Lang::De, "de", "Deutsch"},
        {Lang::Pl, "pl", "Polski"},     {Lang::Uk, "uk", "Українська"}, {Lang::Nl, "nl", "Nederlands"},
    };
    return list;
}

const QHash<QString, QString> &emptyDict()
{
    static const QHash<QString, QString> d;
    return d;
}

QString translated(const QString &en)
{
    if (g_lang == Lang::En)
        return en;
    const QHash<QString, QString> &d = dictionary(g_lang);
    if (d.contains(en))
        return d.value(en);
    // Menu titles carry an "&" accelerator: try without it.
    if (en.contains(QLatin1Char('&'))) {
        QString plain = en;
        plain.remove(QLatin1Char('&'));
        if (d.contains(plain))
            return d.value(plain);
    }
    return en;
}

QString trimAccel(const QString &s)
{
    QString out = s;
    out.remove(QLatin1Char('&'));
    return out;
}

// Re-apply one textual property, remembering the English source in `enText`.
void applyText(QObject *o, const QString &current, const std::function<void(const QString &)> &setter)
{
    if (current.isEmpty())
        return;
    const QString en = o->property("enText").toString();
    const QString applied = o->property("appliedText").toString();
    if (en.isEmpty()) {
        o->setProperty("enText", current);
    } else if (current != en && !applied.isEmpty() && current != applied) {
        o->setProperty("enText", current);
    }
    const QString want = translated(o->property("enText").toString());
    if (current != want)
        setter(want);
    o->setProperty("appliedText", want);
}

// Tooltips go through the same "English source" mechanism (`enTip`).
void applyTip(QWidget *w, const std::function<void(const QString &)> &setter)
{
    const QString tip = w->toolTip();
    if (tip.isEmpty())
        return;
    const QString en = w->property("enTip").toString();
    const QString applied = w->property("appliedTip").toString();
    if (en.isEmpty())
        w->setProperty("enTip", tip);
    else if (tip != en && !applied.isEmpty() && tip != applied)
        w->setProperty("enTip", tip);
    const QString want = translated(w->property("enTip").toString());
    if (tip != want)
        setter(want);
    w->setProperty("appliedTip", want);
}

void applyPlaceholder(QLineEdit *e)
{
    const QString ph = e->placeholderText();
    if (ph.isEmpty())
        return;
    const QString en = e->property("enPlaceholder").toString();
    const QString applied = e->property("appliedPlaceholder").toString();
    if (en.isEmpty())
        e->setProperty("enPlaceholder", ph);
    else if (ph != en && !applied.isEmpty() && ph != applied)
        e->setProperty("enPlaceholder", ph);
    const QString want = translated(e->property("enPlaceholder").toString());
    if (ph != want)
        e->setPlaceholderText(want);
    e->setProperty("appliedPlaceholder", want);
}

void translateTabs(QTabWidget *t)
{
    QStringList en = t->property("enTabs").toStringList();
    if (en.size() != t->count()) {
        en.clear();
        for (int i = 0; i < t->count(); ++i)
            en << t->tabText(i);
        t->setProperty("enTabs", en);
    }
    for (int i = 0; i < t->count() && i < en.size(); ++i) {
        const QString want = translated(trimAccel(en[i]));
        if (t->tabText(i) != want)
            t->setTabText(i, want);
    }
}

} // namespace

const QVector<LangDef> &languages()
{
    return langTable();
}

Lang language()
{
    return g_lang;
}

void setLanguage(Lang lang)
{
    g_lang = lang;
    // Qt's own strings (OK/Cancel, file dialogs, line-edit menus) come from qtbase_<code>.qm.
    // Keep one translator alive and swap the language on every call.
    static QTranslator qtBase;
    QCoreApplication::removeTranslator(&qtBase);
    if (lang == Lang::En)
        return;
    // Qt names its files by locale, not by our short code: zh -> zh_CN, pt -> pt_BR.
    QString code = languageCode(lang);
    if (code == QLatin1String("zh"))
        code = QStringLiteral("zh_CN");
    else if (code == QLatin1String("pt"))
        code = QStringLiteral("pt_BR");
    const QString name = QStringLiteral("qtbase_") + code;
    const QStringList dirs{
        QLibraryInfo::path(QLibraryInfo::TranslationsPath),
        QCoreApplication::applicationDirPath() + QStringLiteral("/translations"),
    };
    for (const QString &dir : dirs)
        if (qtBase.load(name, dir)) {
            QCoreApplication::installTranslator(&qtBase);
            return;
        }
}

QString languageCode(Lang lang)
{
    for (const LangDef &d : langTable())
        if (d.id == lang)
            return QString::fromLatin1(d.code);
    return QStringLiteral("en");
}

Lang languageFromCode(const QString &code)
{
    QString c = code.trimmed().toLower();
    c.replace(QLatin1Char('_'), QLatin1Char('-'));
    if (c.isEmpty())
        return Lang::En;
    const QString primary = c.section(QLatin1Char('-'), 0, 0);
    for (const LangDef &d : langTable())
        if (primary == QLatin1String(d.code))
            return d.id;
    return Lang::En;
}

Lang systemLanguage()
{
    const QStringList ui = QLocale::system().uiLanguages();
    for (const QString &name : ui) {
        const Lang l = languageFromCode(name);
        if (l != Lang::En)
            return l;
    }
    if (!ui.isEmpty())
        return Lang::En;
    return languageFromCode(QLocale::system().name());
}

QStringList languageLabels()
{
    QStringList out;
    for (const LangDef &d : langTable())
        out << QString::fromUtf8(d.native);
    return out;
}

const QHash<QString, QString> &dictionary(Lang lang)
{
    switch (lang) {
    case Lang::Zh: return dictZh();
    case Lang::Es: return dictEs();
    case Lang::Fr: return dictFr();
    case Lang::Pt: return dictPt();
    case Lang::Ru: return dictRu();
    case Lang::Ja: return dictJa();
    case Lang::Ko: return dictKo();
    case Lang::De: return dictDe();
    case Lang::Pl: return dictPl();
    case Lang::Uk: return dictUk();
    case Lang::Nl: return dictNl();
    default: return emptyDict();
    }
}

QString trx(const QString &en)
{
    return translated(en);
}

QString trArgs(const QString &en, const QStringList &args)
{
    QString s = translated(en);
    for (int i = 0; i < args.size(); ++i)
        s.replace(QStringLiteral("{%1}").arg(i), args[i]);
    return s;
}

void retranslateWidgets(QWidget *root)
{
    if (!root)
        return;
    for (QAbstractButton *b : root->findChildren<QAbstractButton *>())
        applyText(b, b->text(), [b](const QString &s) { b->setText(s); });
    for (QLabel *l : root->findChildren<QLabel *>())
        applyText(l, l->text(), [l](const QString &s) { l->setText(s); });
    for (QGroupBox *g : root->findChildren<QGroupBox *>())
        applyText(g, g->title(), [g](const QString &s) { g->setTitle(s); });
    for (QDockWidget *d : root->findChildren<QDockWidget *>())
        applyText(d, d->windowTitle(), [d](const QString &s) { d->setWindowTitle(s); });
    for (QTabWidget *t : root->findChildren<QTabWidget *>())
        translateTabs(t);
    const auto translateCombo = [](QComboBox *c) {
        if (c->property("noTranslate").toBool())
            return;
        QStringList en = c->property("enItems").toStringList();
        if (en.size() != c->count()) {
            en.clear();
            for (int i = 0; i < c->count(); ++i)
                en << c->itemText(i);
            c->setProperty("enItems", en);
        }
        for (int i = 0; i < c->count() && i < en.size(); ++i) {
            const QString want = translated(en[i]);
            if (c->itemText(i) != want)
                c->setItemText(i, want);
        }
        // A combo can also show a word while it is empty ("No tinySA in DFU mode found").
        const QString ph = c->placeholderText();
        if (ph.isEmpty())
            return;
        QString enPh = c->property("enPlaceholder").toString();
        const QString appliedPh = c->property("appliedPlaceholder").toString();
        if (enPh.isEmpty() || (ph != enPh && !appliedPh.isEmpty() && ph != appliedPh)) {
            enPh = ph;
            c->setProperty("enPlaceholder", ph);
        }
        const QString wantPh = translated(enPh);
        if (ph != wantPh)
            c->setPlaceholderText(wantPh);
        c->setProperty("appliedPlaceholder", wantPh);
    };
    for (QComboBox *c : root->findChildren<QComboBox *>())
        translateCombo(c);
    for (QLineEdit *e : root->findChildren<QLineEdit *>())
        applyPlaceholder(e);
    // A spin box can show a word for its minimum ("Auto"): remember it like any other text.
    for (QSpinBox *sb : root->findChildren<QSpinBox *>()) {
        const QString en = sb->property("enSpecial").toString();
        if (en.isEmpty())
            sb->setProperty("enSpecial", sb->specialValueText());
        const QString want = translated(sb->property("enSpecial").toString());
        if (sb->specialValueText() != want)
            sb->setSpecialValueText(want);
    }
    for (QTableWidget *t : root->findChildren<QTableWidget *>()) {
        for (int col = 0; col < t->columnCount(); ++col) {
            if (QTableWidgetItem *h = t->horizontalHeaderItem(col)) {
                if (h->data(Qt::UserRole + 1).toString().isEmpty())
                    h->setData(Qt::UserRole + 1, trimAccel(h->text()));
                const QString want = translated(h->data(Qt::UserRole + 1).toString());
                if (trimAccel(h->text()) != want)
                    h->setText(want);
            }
        }
    }
    for (QWidget *w : root->findChildren<QWidget *>())
        applyTip(w, [w](const QString &s) { w->setToolTip(s); });
    for (QWidget *w : root->findChildren<QWidget *>()) {
        const QString t = w->windowTitle();
        if (!t.isEmpty())
            applyText(w, t, [w](const QString &s) { w->setWindowTitle(s); });
    }
    if (!root->windowTitle().isEmpty())
        applyText(root, root->windowTitle(), [root](const QString &s) { root->setWindowTitle(s); });
    if (auto *self = qobject_cast<QComboBox *>(root))
        translateCombo(self);
    if (auto *self = qobject_cast<QTabWidget *>(root))
        translateTabs(self);
    applyTip(root, [root](const QString &s) { root->setToolTip(s); });
    for (QAction *a : root->findChildren<QAction *>())
        applyText(a, a->text(), [a](const QString &s) { a->setText(s); });
}

QStringList clippedTexts(QWidget *root)
{
    // Only what the user can see: a hidden page or a closed dialog has no clipping to show.
    const auto shown = [](QWidget *w) {
        for (QWidget *p = w; p; p = p->parentWidget())
            if (p->isHidden())
                return false;
        return true;
    };
    QStringList out;
    const auto check = [&](QWidget *w, const QString &text) {
        if (text.isEmpty() || text.contains('\n') || !shown(w))
            return;  // a multi-line label wraps instead of clipping
        if (auto *l = qobject_cast<QLabel *>(w); l && l->wordWrap())
            return;
        const int need = w->fontMetrics().horizontalAdvance(text);
        const int have = w->contentsRect().width();
        if (need > have * 1.15 + 4)  // clearly cut, not a couple of pixels of slack
            out << QString("%1: \"%2\" wants %3 px, got %4")
                       .arg(w->objectName().isEmpty() ? QString(w->metaObject()->className()) : w->objectName(), text)
                       .arg(need)
                       .arg(have);
    };
    for (QWidget *w : root->findChildren<QWidget *>()) {
        if (auto *l = qobject_cast<QLabel *>(w))
            check(w, l->text());
        else if (auto *b = qobject_cast<QAbstractButton *>(w))
            check(w, b->text());
        // combos size themselves to their items and group boxes to their children: not text clipping
    }
    return out;
}
