#include "QtRocket/gui/dialogs/LicenseDialog.h"

#include <algorithm>

#include <QApplication>
#include <QBoxLayout>
#include <QDialog>
#include <QHBoxLayout>
#include <QLabel>
#include <QLayout>
#include <QPushButton>
#include <QSize>
#include <QString>
#include <QVBoxLayout>
#include <QWidget>
#include <Qt>

#include "QtRocket/gui/dialogs/ModalDialog.h"
#include "QtRocket/gui/util/Icons.h"
#include "QtRocket/gui/util/LicenseTexts.h"
#include "QtRocket/gui/util/MakeChild.h"
#include "QtRocket/gui/widgets/DescriptionArea.h"
#include "QtRocket/gui/widgets/StyledLabel.h"
#include "QtRocket/util/BugError.h"

namespace QtRocket::Gui
{

LicenseDialog::LicenseDialog(QWidget* parent)
  : QDialog(parent),
    m_logo(makeChild<QLabel>(this)),
    m_title(makeChild<StyledLabel>(this,
                                   //: Not translated in OpenRocket (LicenseDialog.java): the title
                                   //: above the licences
                                   tr("Software Licenses"), kTitleSize)),
    m_licenses(makeChild<DescriptionArea>(this, kLicensesRows)),
    //: dlg.but.close
    m_close(makeChild<QPushButton>(this, tr("Close")))
{
    setObjectName(QStringLiteral("licenseDialog"));
    //: Not translated in OpenRocket (LicenseDialog.java: "OpenRocket license"): the window's title
    setWindowTitle(tr("QtRocket license"));
    // new JDialog(parent, true): modal to the application.
    setWindowModality(Qt::ApplicationModal);

    m_logo->setObjectName(QStringLiteral("logoLabel"));
    m_logo->setPixmap(Icons::applicationLogo());
    m_title->setObjectName(QStringLiteral("titleLabel"));
    m_licenses->setObjectName(QStringLiteral("info"));
    m_close->setObjectName(QStringLiteral("close"));

    // info.setTextFont(Label.font); info.setText(the licences). Selectable, by the mouse and the
    // keys (Ctrl+A), as Swing's editor pane; nothing in them is a link.
    m_licenses->setTextFont(QApplication::font("QLabel"));
    m_licenses->setDescription(licensesText());
    m_licenses->setTextInteractionFlags(Qt::TextSelectableByMouse | Qt::TextSelectableByKeyboard);
    // "width 700lp, height 250lp, pushy, grow".
    m_licenses->setMinimumSize(kLicensesWidth, kLicensesHeight);

    // MigLayout("fill"): the logo ("top") and the title ("ax 50%, pushx, wrap para"), the texts
    // below them ("newline, ..., spanx, wrap para"), Close at the right ("spanx, right").
    auto* content = makeChild<QVBoxLayout>(this);
    content->setSpacing(0);
    auto* top = makeChild<QWidget>(this);
    top->setObjectName(QStringLiteral("topPanel"));
    auto* topLayout = makeChild<QHBoxLayout>(top);
    topLayout->setContentsMargins(0, 0, 0, 0);
    topLayout->addWidget(m_logo, 0, Qt::AlignTop);
    topLayout->addWidget(m_title, 1, Qt::AlignCenter);
    content->addWidget(top);
    content->addSpacing(kParagraphGap);
    content->addWidget(m_licenses, 1);
    content->addSpacing(kParagraphGap);
    content->addWidget(m_close, 0, Qt::AlignRight);

    // GUIUtil.setDisposableDialogOptions(this, close): Close the default button, Escape closes.
    m_close->setDefault(true);
    connect(m_close, &QPushButton::clicked, this, &QDialog::reject);

    // pack(): the layout's sizes first (an offscreen window shown with them unset warns), then
    // the size of the content with the texts at their preferred height: MigLayout's "height
    // 250lp" overrides the height of DescriptionArea(20)'s rows, which the layout's hint holds.
    content->activate();
    const int rowsHeight = m_licenses->sizeHint().height();
    resize(sizeHint() - QSize(0, std::max(0, rowsHeight - kLicensesHeight)));
}

void LicenseDialog::showDialog(QWidget* parent)
{
    // new LicenseDialog(parent).setVisible(true), made for the call so that a window closed while
    // it is open takes it along.
    ModalDialog<LicenseDialog> dialog(parent);
    dialog.exec();
}

QString LicenseDialog::textHeading(LicenseTexts::Text text)
{
    switch (text)
    {
        case LicenseTexts::Text::QTROCKET_LICENSE:
            return QStringLiteral("LICENSE");
        case LicenseTexts::Text::NOTICE:
            return QStringLiteral("NOTICE");
        case LicenseTexts::Text::COMPONENT_DATABASE_LICENSE:
            return QStringLiteral("data/components/database/LICENSE");
        case LicenseTexts::Text::DEJAVU_FONTS_LICENSE:
            return QStringLiteral("data/fonts/dejavu/LICENSE");
        case LicenseTexts::Text::LGPL_3:
            return QStringLiteral("packaging/licenses/LGPL-3.0.txt");
        case LicenseTexts::Text::QT_THIRD_PARTY_NOTICES:
            return QStringLiteral("packaging/licenses/QT-THIRD-PARTY-NOTICES.txt");
    }
    QTROCKET_UNREACHABLE();
}

QString LicenseDialog::licensesText()
{
    QString html;
    for (const LicenseTexts::Text text : kShownTexts)
    {
        // The file as it is: its lines and spaces kept, escaped for HTML.
        html += QStringLiteral("<p><b>") + textHeading(text).toHtmlEscaped() +
                QStringLiteral("</b></p><p style=\"white-space: pre-wrap\">") +
                LicenseTexts::text(text).toHtmlEscaped() + QStringLiteral("</p>");
    }
    return html;
}

}  // namespace QtRocket::Gui
