#pragma once

// A translator for the tests of what is translated at all: it translates every text of every
// context to "[<English text>]", so that a text that no tr() was asked for stands out unmarked.
// InstalledMarkingTranslator installs one for as long as it lives. (KeyTranslator.h's knows the
// enum texts alone and shows their keys.)

#include <QCoreApplication>
#include <QLatin1Char>
#include <QString>
#include <QTranslator>

namespace QtRocket::Gui::Test
{

/// A translator that knows every text: "[<English text>]".
class MarkingTranslator : public QTranslator
{
public:
    [[nodiscard]] QString translate(const char* /*context*/, const char* sourceText,
                                    const char* /*disambiguation*/, int /*n*/) const override
    {
        return QLatin1Char('[') + QString::fromUtf8(sourceText) + QLatin1Char(']');
    }

    [[nodiscard]] bool isEmpty() const override { return false; }
};

/// Installs a MarkingTranslator for as long as it lives.
class InstalledMarkingTranslator
{
public:
    InstalledMarkingTranslator() { QCoreApplication::installTranslator(&m_translator); }
    ~InstalledMarkingTranslator() { QCoreApplication::removeTranslator(&m_translator); }
    InstalledMarkingTranslator(const InstalledMarkingTranslator&)            = delete;
    InstalledMarkingTranslator& operator=(const InstalledMarkingTranslator&) = delete;
    InstalledMarkingTranslator(InstalledMarkingTranslator&&)                 = delete;
    InstalledMarkingTranslator& operator=(InstalledMarkingTranslator&&)      = delete;

private:
    MarkingTranslator m_translator;
};

}  // namespace QtRocket::Gui::Test
